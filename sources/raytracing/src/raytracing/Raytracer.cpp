#include "raytracing/Raytracer.h"
#include "../stdafx.h"

#include "raytracing/ATrousDenoiser.h"
#include "raytracing/AdaptiveRounds.h"
#include "raytracing/ImageTiles.h"
#include "raytracing/IrradianceCache.h"
#include "raytracing/PassLoad.h"
#include "raytracing/PixelFeatures.h"
#include "raytracing/PixelRays.h"
#include "raytracing/shading/lens/diffract_image.h"
#include "raytracing/shading/lens/smooth_blurred_guides.h"
#include "raytracing/RenderProgress.h"
#include "raytracing/SubSampleSpread.h"
#include "raytracing/even_pixel_contexts.h"
#include "raytracing/pixel_context.h"

#include "raytracing/scene/SceneObject.h"
#include "raytracing/shading/DispersedIndices.h"
#include "raytracing/shading/LightInfo.h"
#include "raytracing/shading/LightShare.h"
#include "raytracing/shading/ObjectShader.h"
#include "raytracing/shading/RayMedia.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/beer_lambert_transmittance.h"
#include "raytracing/shading/brdf/apply_brdf.h"
#include "raytracing/shading/brdf/refracted_lobe_roughness.h"
#include "raytracing/shading/brdf/SpecularFresnel.h"
#include "raytracing/shading/brdf/surface_fresnel.h"
#include "raytracing/shading/caustics/CausticMap.h"
#include "raytracing/shading/caustics/bends_light.h"
#include "raytracing/shading/caustics/trace_caustics.h"
#include "raytracing/shading/water/CausticNets.h"
#include "raytracing/shading/ViewMedium.h"
#include "raytracing/shading/fog/Fog.h"
#include "raytracing/shading/fog/FogWay.h"
#include "raytracing/shading/fog/PrimaryFog.h"
#include "raytracing/shading/fog/UnsampledFogLights.h"
#include "raytracing/shading/fog/scatter_in_fog.h"
#include "raytracing/shading/heat/HeatPlumes.h"
#include "raytracing/shading/heat/SkyCourse.h"
#include "raytracing/shading/heat/radiometer.h"
#include "raytracing/shading/spectral/SensorResponse.h"
#include "raytracing/shading/spectral/SigmoidTable.h"
#include "raytracing/shading/spectral/spectrum.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include "raytracing/common/StatisticsCookie.h"
#include "raytracing/shading/shaders/EnvironmentLight.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <chrono>
#include <cmath>
#include <limits>
#include <logging.h>
#include <profileapi.h>

static const auto Log = logging::scope("Raytracer");

namespace raytracer
{
    namespace
    {
        // Seeds of the secondary rays: the transmitted one and the sample-th reflected one (traceGlossyReflection
        // derives the same seeds 8 at a time with deriveSeeds), the diffuse rays' and the rough transmission's from
        // these values on
        constexpr UInt_32 TransmissionSeed = 0u;
        constexpr UInt_32 DiffuseSeeds = 0x4000u;
        constexpr UInt_32 RoughTransmissionSeeds = 0x8000u;
        // a dispersive refraction's groups, by their first lane
        constexpr UInt_32 DispersionSeeds = 0x7000u;

        // The sample sequences of a rough transmission and of the diffuse rays, derived from the strata seed (the area
        // lights take 0x1000 and the following values, one per light)
        constexpr UInt_32 TransmissionSequenceSeed = 0x2000u;
        constexpr UInt_32 DiffuseSequenceSeed = 0x3000u;
        // the lane whose index refracts a dispersive rough transmission's first sample, derived from the strata seed
        constexpr UInt_32 DispersionStrategySeed = 0xd000u;

        // Subsurface scattering: the seeds of the entry points' light sampling and of their picks from this value on,
        // the points' sample sequence and those of the entry points' area lights (derived from the strata seed)
        constexpr UInt_32 SubsurfaceSeeds = 0xa000u;
        constexpr UInt_32 SubsurfaceSequenceSeed = 0x8000u;
        constexpr UInt_32 SubsurfaceEntrySequenceSeeds = 0x9000u;

        // The most crossings of a probe ray with the object among which an entry point is picked
        constexpr ASizeT MaxProbeCrossings = 8;

        // The hash of an irradiance record's pixel that picks its spectral context
        constexpr UInt_32 RecordContextSeed = 0x5000u;

        // what a ray finds behind a cutout that covers it in part (traceThroughCutouts)
        constexpr UInt_32 CutoutSeed = 0xc400u;

        // The place of a ray's way that says whether its air has the sky's light, and how far (m) that place may lie
        // from the ray's start: farther ways are the open sky's
        constexpr UInt_32 AirSeed = 0xa100u;
        constexpr auto OpenAir = static_cast<Float>(2000);

        // The irradiance records one thread takes at a time, each chunk with a fresh shadow cache: at most so many, and
        // fewer where a level has few of them, so that it still has this many chunks for the threads (whatever their
        // number: the shadow cache's counters don't depend on it). In chunks of 16, the 256 records of a preview's
        // coarsest level kept half of 32 threads waiting (an imbalance of 3.4 in the Cornell box)
        constexpr int MostRecordsPerChunk = 16;
        constexpr int LeastRecordChunks = 128;

        // Irradiance caching: Ward's accuracy a, the coverage from which the records alone give a hit's irradiance (a
        // single record within 2/3 of its validity radius; less blends them with the hit's own rays), the grids of the
        // records' levels (in pixels, coarse to fine), the span of a record's validity radius a R (in pixels at its
        // distance: from MinRecordPixels to twice its level's grid, the cap) and its rays per diffuseSamples
        constexpr auto IrradianceAccuracy = static_cast<Float>(0.1);

        // The irradiance records up to which a render keeps those of the render before it
        // (RaytraceParameters::keepIrradianceRecords); beyond them it starts anew
        constexpr ASizeT MaxKeptRecords = 200000;
        const auto FullCoverage = Half<Float>();
        constexpr int CoarsestRecordGrid = 32;
        constexpr int FinestRecordGrid = 4;
        const auto MinRecordPixels = OneHalf<Float>();
        constexpr ASizeT RecordRaysPerDiffuseSample = 16;
        constexpr ASizeT MinRecordRays = 256;

        // A record's rays are limited to this many times their mean radiance (twice: the mean of the limited rays
        // again): a rare bright path one of them catches (a light's highlight or caustic through a mirror or glass,
        // unclamped with glossyClamp 0) would otherwise spread over the record's area as a blotch. Paths that at
        // least 1 in 64 of the rays take stay whole: with 1 in 16, surfaces lit by a small bright part of their view
        // (a patch of sunlight on a ceiling) were up to 15 % too dark.
        constexpr auto RecordOutlierFactor = static_cast<Float>(64);

        [[nodiscard]] UInt_32 reflectionSeed(const UInt_32 seed, const ASizeT sample) noexcept
        {
            return deriveSeed(seed, static_cast<UInt_32>(sample) + One<UInt_32>());
        }

        // The seed of a pixel's sub-sample; seedOffset 0 keeps the default pattern (sub-samples stay below the stride)
        [[nodiscard]] UInt_32
        primarySeed(const ASizeT imageIndex, const ASizeT subSample, const UInt_32 seedOffset) noexcept
        {
            constexpr UInt_32 SeedOffsetStride = 0x10000u;
            return deriveSeed(
                static_cast<UInt_32>(imageIndex), static_cast<UInt_32>(subSample) + seedOffset * SeedOffsetStride
            );
        }

        // Whether rays for a share of the pixel are below the visibility cutoff, or the share is no number: a NaN (from
        // indices outside a dispersion law's domain) passed `share < cutoff`, and every hit below it then took the most
        // rays its count allows (`clamp` gives NaN the upper bound), each of them again, down to the trace depth
        [[nodiscard]] bool belowCutoff(const Float share, const Float cutoff) noexcept
        {
            return !(share >= cutoff);
        }

        // The number of glossy reflection rays of a rough surface: up to glossySamples, fewer the less the reflection
        // adds to the pixel and the narrower its lobe
        [[nodiscard]] ASizeT glossyReflectionSamples(
            const ASizeT glossySamples, const Float reflectionVisibilityIndex, const Float roughness
        ) noexcept
        {
            const auto lobeWidth = min(One<Float>(), Two<Float>() * Two<Float>() * roughness);
            const auto maxSamples = static_cast<Float>(glossySamples);
            return static_cast<ASizeT>(
                clamp(vectorization::ceil(maxSamples * reflectionVisibilityIndex * lobeWidth), One<Float>(), maxSamples)
            );
        }

        // The number of diffuse rays of a hit: up to diffuseSamples, fewer the less its diffuse reflection adds to the
        // pixel
        [[nodiscard]] ASizeT
        diffuseReflectionSamples(const ASizeT diffuseSamples, const Float diffuseVisibilityIndex) noexcept
        {
            const auto maxSamples = static_cast<Float>(diffuseSamples);
            return static_cast<ASizeT>(
                clamp(vectorization::ceil(maxSamples * diffuseVisibilityIndex), One<Float>(), maxSamples)
            );
        }

        // The lanes from first to last (bits)
        [[nodiscard]] UInt_32 laneBits(const ASizeT first, const ASizeT last) noexcept
        {
            const auto upTo = (One<UInt_32>() << (last + One<ASizeT>())) - One<UInt_32>();
            return upTo & ~((One<UInt_32>() << first) - One<UInt_32>());
        }

        // Each lane's number, 0 to 7
        [[nodiscard]] spectral::SpectralVector laneNumbers() noexcept
        {
            return spectral::SpectralVector(
                Float4(Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3)),
                Float4(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7))
            );
        }

        // The lanes from first to last as a mask
        [[nodiscard]] spectral::SpectralVector::VectorBoolType
        laneRange(const ASizeT first, const ASizeT last) noexcept
        {
            const auto lane = laneNumbers();
            return (lane >= spectral::SpectralVector(static_cast<Float>(first)))
                & (lane <= spectral::SpectralVector(static_cast<Float>(last)));
        }

        // A spectrum's visible largest value (SpectralContext::visibleMax) as the ray sees it: over the lanes it
        // carries (Raytrace::lanes), per that of white light over them. A group of a dispersive refraction carries the
        // light of its own lanes only: by all lanes' largest value, a group inside a prism of Abbe number 1 reflected
        // with the weight of a violet lane that reflected totally, at full importance up to the trace depth (8.5 times
        // the rays of SF11). A ray of all lanes, every ray without dispersion, takes visibleMax itself
        [[nodiscard]] Float visibleMaxOf(const Raytrace& raytrace, const spectral::SpectralVector& spectrum) noexcept
        {
            const auto& context = *raytrace.spectralContext;
            if (raytrace.lanes == Raytrace::AllLanes)
            {
                return context.visibleMax(spectrum);
            }
            const auto lanes = laneRange(
                static_cast<ASizeT>(std::countr_zero(raytrace.lanes)),
                static_cast<ASizeT>(std::bit_width(raytrace.lanes)) - One<ASizeT>()
            );
            const auto visibility = select(lanes, context.visibility, Zero<spectral::SpectralVector>());
            const auto white = spectral::spectralMax(visibility);
            return white > Zero<Float>() ? spectral::spectralMax(spectrum * visibility) / white : Zero<Float>();
        }

        // The light of the discs of directional lights (a sky's sun) that a ray meets as it leaves the scene. In the
        // guides one stands apart from the smooth glass or mirror that shows it: with that surface's guides alone its
        // few pixels, thousands of times as bright as the sky beside them, were outliers that the denoiser spread over
        // the surface, a white blot
        [[nodiscard]] spectral::Spectrum
        discLight(const Raytrace& raytrace, const SceneShader& sceneShader) noexcept
        {
            // no surface's albedo comes near, nor what a thermal camera has in its place
            constexpr auto DiscGuide = static_cast<Float>(1e6);
            const auto& direction = raytrace.rayCast.ray.direction;
            const auto [light, distance] = raytrace.spectralContext->discRadiance(direction);
            // (a branch: hardly a ray meets a disc)
            if (!(spectral::spectralMax(light) > Zero<Float>()))
            {
                return light;
            }
            if (raytrace.features)
            {
                raytrace.features->albedo = zeroW(Float4(DiscGuide));
            }
            const auto* const background = sceneShader.getBackgroundShader();
            const auto spread = vectorization::abs(raytrace.cone.angle());
            return background
                       ? light * background->passesDiscs(
                             sceneShader.backgroundQuery(
                                 direction, *raytrace.spectralContext, spread, false, raytrace.rayCast.ray.origin
                             ),
                             distance
                         )
                       : light;
        }

        // Whether the light that the ray finds where it looks for a light, straight from its origin, is one that the
        // photons bring to the surface where its path began: it comes from an object that casts caustics
        [[nodiscard]] bool leavesToPhotons(const Raytrace& raytrace) noexcept
        {
            const auto* const from = raytrace.originIntersection;
            // (every object a ray hits is an ObjectShader)
            return raytrace.spectralContext->caustics && from && from->object && from->object->isFinite()
                // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
                && static_cast<const ObjectShader*>(from->object)->castsCaustics(*from);
        }

        // The faces that a ray refracted at a hit doesn't see, by the media beyond the surface (none: air): inside an
        // object the front faces. A ray that doesn't cull faces goes on so, and tells its side by the normal
        [[nodiscard]] Float4::VectorBoolType
        cullingBeyond(const Raytrace& incidentRaytrace, const RayMedia& beyond) noexcept
        {
            return notCulled(incidentRaytrace.rayCast)
                       ? incidentRaytrace.rayCast.cullingMask
                       : cullingOrientationToMask(beyond.empty() ? NegativeOne<Int>() : One<Int>());
        }

        // Whether the way of a ray that is refracted at the hit is a bent one (Raytrace::bent): where it leaves an
        // object that bends the light, by the normals where it entered and leaves it. Asked with photons alone
        [[nodiscard]] bool bendsOn(
            const Raytrace& raytrace, const bool leavingMaterial, const BRDFParameters& brdf
        ) noexcept
        {
            if (!raytrace.spectralContext->caustics || !raytrace.lightShare)
            {
                return false;
            }
            const auto* const entry = raytrace.originIntersection;
            return raytrace.bent
                || (leavingMaterial && entry
                    && bendsLight(entry->smoothedNormal, brdf.intersection.smoothedNormal, brdf.surface.refractionEta));
        }

        // The weight of the reflection (the specular lobe's reflectance towards the viewer, its weight included, by its
        // visible largest value: SpectralContext::visibleMax), on which the reflected rays' visibility index and
        // importance and the cutoff of the reflection depend
        [[nodiscard]] Float reflectionWeightOf(const BRDFParameters& brdf, const Raytrace& raytrace) noexcept
        {
            return visibleMaxOf(raytrace, brdf.reflectanceCoefficient);
        }

        // The number of glossy reflection rays traceReflection will trace at the hit, 0 for none: the light's
        // highlights weigh their shadow rays against them
        [[nodiscard]] ASizeT glossyRaysOf(
            const Raytrace& raytrace, const Float maxDistance, const RaytraceConfiguration& configuration,
            const BRDFParameters& brdf
        ) noexcept
        {
            const auto roughness = x(brdf.surface.roughness);
            const auto reflectionWeight = reflectionWeightOf(brdf, raytrace);
            if (raytrace.traceDepth >= configuration.maxTraceDepth || maxDistance <= Zero<Float>()
                || configuration.glossySamples == Zero<ASizeT>() || !(roughness > brdf::MirrorRoughness)
                || belowCutoff(raytrace.importance * reflectionWeight, configuration.visibilityCutoff))
            {
                return Zero<ASizeT>();
            }
            return glossyReflectionSamples(
                configuration.glossySamples, raytrace.visibilityIndex * reflectionWeight, roughness
            );
        }

        // The diffuse rays a hit gathers its indirect light with (traceDiffuseReflection, or the irradiance records it
        // interpolates), against which an environment light weighs its diffuse light: diffuseSamples where it gathers,
        // 0 where it doesn't (the count is the same for every hit, so that the rays and the environment light's shadow
        // rays weigh a direction alike)
        [[nodiscard]] ASizeT diffuseRaysOf(
            const Raytrace& raytrace, const Float maxDistance, const RaytraceConfiguration& configuration,
            const BRDFParameters& brdf
        ) noexcept
        {
            if (const auto diffuseWeight = visibleMaxOf(raytrace, brdf.surface.diffusion.data);
                configuration.diffuseSamples == Zero<ASizeT>() || raytrace.diffuseBounce
                || raytrace.traceDepth >= configuration.maxTraceDepth || maxDistance <= Zero<Float>()
                || !(diffuseWeight > Zero<Float>())
                || belowCutoff(raytrace.importance * diffuseWeight, configuration.visibilityCutoff))
            {
                return Zero<ASizeT>();
            }
            return configuration.diffuseSamples;
        }

        // What the specular lobe leaves of light from all directions alike (1 without a lobe), for the diffuse base
        // under it: the share of the irradiance the diffuse rays gather (the records keep the irradiance itself, for
        // any material)
        spectral::SpectralVector uniformDiffuseShare(const BRDFParameters& brdf) noexcept
        {
            if (!brdf.fresnel.reflects())
            {
                return One<spectral::SpectralVector>();
            }
            return One<spectral::SpectralVector>() - brdf.fresnel.averageAlbedo(x(brdf.surface.roughness));
        }

        // The light that a primary ray brings the image: a thermal camera's rays leave the air's heat out (HeatContext)
        [[nodiscard]] spectral::Spectrum primaryLight(
            const spectral::Spectrum& traced, const SpectralContext& spectralContext
        ) noexcept
        {
            // a branch, once per sub-sample
            return spectralContext.heat ? traced + spectralContext.heat->surroundings() : traced;
        }

        // What an opaque surface of one temperature emits of a blackbody's heat towards the ray: what it doesn't
        // reflect from there (Kirchhoff), its specular lobe as the reflection takes it (a mirror's or a rough one's)
        // and its diffuse base under it. So an enclosure of one temperature shows that everywhere, whatever its walls
        // reflect
        spectral::SpectralVector
        emittedShare(const BRDFParameters& brdf, const RaytraceConfiguration& configuration) noexcept
        {
            const auto undiffused = One<spectral::SpectralVector>() - brdf.surface.diffusion.data;
            if (!brdf.fresnel.reflects())
            {
                return undiffused;
            }
            const auto roughness = x(brdf.surface.roughness);
            const auto mirrors = !(roughness > brdf::MirrorRoughness) || configuration.glossySamples == Zero<ASizeT>();
            const auto reflected =
                mirrors ? brdf.reflectanceCoefficient
                        : brdf.fresnel.directionalAlbedo(x(abs(brdf.intersection.smoothedNdotI)), roughness);
            return undiffused * (One<spectral::SpectralVector>() - reflected);
        }

        // What a transmissive surface's diffusion leaves of the light its specular lobe lets pass: the transmission and
        // the diffuse reflection share it (1 - the diffusion, at least 0)
        spectral::SpectralVector undiffusedShare(const BRDFParameters& brdf) noexcept
        {
            return max(One<spectral::SpectralVector>() - brdf.surface.diffusion.data, Zero<spectral::SpectralVector>());
        }

        // The seeds of a random walk's steps (each walk's from the incident ray's seed), of the walks' entry directions'
        // sequence and of the sequences of the lights' samples where the walks leave
        constexpr UInt_32 WalkSeeds = 0xd000u;
        constexpr UInt_32 WalkSequenceSeed = 0xb000u;
        constexpr UInt_32 WalkExitSequenceSeeds = 0xb400u;
        // The share of a hit's entry points with indirect light of their own from which the hit gathers none itself
        constexpr auto EntriesCovered = static_cast<Float>(0.999);
        // The seeds of the entry points' own diffuse rays (the profile's and the walks') and of their sequences
        constexpr UInt_32 EntryRaySeeds = 0xc800u;
        constexpr UInt_32 EntrySequenceSeeds = 0xcc00u;
        // Where the object is thin enough at a hit for light to pass (the light that the slowest wavelength lets through
        // its thickness along the hit's normal is at least e^(-FarWalkDepth)), the hit takes half as many walks again,
        // and of every FarWalkCycle walks all but the first are guided to the far side of the object
        // (shading::RandomWalk): half of them leave through the near side all the same, and the far side's light, a
        // lamp behind the object, is what makes the noise
        constexpr ASizeT FarWalkCycle = 3;
        constexpr auto FarWalkDepth = static_cast<Float>(7);

        // What light warmed a surface: the sequence of the samples' times, places and sides, their seeds, and those of
        // the diffuse ray of each and of its sequence
        constexpr UInt_32 WarmthSequenceSeed = 0xf800u;
        constexpr UInt_32 WarmthSampleSeeds = 0xf900u;
        constexpr UInt_32 WarmthRaySeeds = 0xfa00u;
        constexpr UInt_32 WarmthRaySequenceSeed = 0xfb00u;

        // The further bounces of heat (traceHeatBounce): whether a diffuse ray's hit sends one on, the ray's seed and
        // its sequence's
        constexpr UInt_32 HeatBounceSeed = 0xfc00u;
        constexpr UInt_32 HeatBounceRaySeeds = 0xfd00u;
        constexpr UInt_32 HeatBounceSequenceSeed = 0xfe00u;

        // The seeds of a thin translucent surface's far side: its lights' samples, its diffuse rays and their sequence
        constexpr UInt_32 TranslucentSeed = 0xe000u;
        constexpr UInt_32 TranslucentRaySeeds = 0xe800u;
        constexpr UInt_32 TranslucentSequenceSeed = 0xf000u;
        constexpr UInt_32 TranslucentLightSequenceSeed = 0xf400u;

        // The nearest crossing of the ray with the bounds of the object's part of the material (the whole object's
        // with ObjectGeometry::AnyMaterial) or, where it shares its scattering medium with others
        // (ObjectShader::getScatteringGroup), with any object of the group; crossing.object is the object crossed.
        // within: the crossing lies inside its object, where a part of another material begins, and is no surface
        [[nodiscard]] Float mediumCrossing(
            const ObjectGeometry& object, const UInt_32 material, const ObjectShader::ScatteringGroup* const group,
            const RayCast& rayCast, const SceneIntersection* const from, SceneIntersection& crossing, bool& within
        )
        {
            if (!group)
            {
                const auto distance = object.findMaterialCrossing(rayCast, from, material, crossing, within);
                crossing.object = &object;
                return distance;
            }
            auto nearest = std::numeric_limits<Float>::max();
            SceneIntersection candidate;
            within = false;
            for (const auto& member : *group)
            {
                auto inside = false;
                const auto distance = member.object->findMaterialCrossing(
                    rayCast, from, member.object == &object ? material : member.material, candidate, inside
                );
                if (!outOfReach(rayCast, distance) && distance < nearest)
                {
                    nearest = distance;
                    crossing = candidate;
                    crossing.object = member.object;
                    within = inside;
                }
            }
            return nearest;
        }

        // The material whose part of the hit's object is its scattering medium: the hit's, where the hit lies on that
        // part (a ray into the object leaves it first); the whole object where it doesn't (the material of a
        // subtracted CSG operand is its cut's surface only)
        [[nodiscard]] UInt_32 mediumMaterialAt(const SceneIntersection& intersection)
        {
            const auto probe = RayCast(
                Ray(intersection.vertex, -intersection.surfaceNormal), cullingOrientationToMask(Zero<Int>()),
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                std::numeric_limits<Float>::max()
            );
            SceneIntersection crossing;
            auto within = false;
            const auto distance =
                intersection.object->findMaterialCrossing(probe, &intersection, intersection.material, crossing, within);
            return !outOfReach(probe, distance) && dot3(probe.ray.direction, crossing.surfaceNormal) > Zero<Float>()
                       ? intersection.material
                       : ObjectGeometry::AnyMaterial;
        }

        // Whether the point lies inside an object of the scattering group other than `except`: a ray from it along the
        // direction leaves such an object first. For the surfaces inside a medium of several objects, which are none:
        // the faces that touching pieces share, the parts of overlapping ones inside each other.
        [[nodiscard]] bool insideAnother(
            const ObjectShader::ScatteringGroup& group, const ObjectGeometry* const except, const Float4& point,
            const Float4& direction
        )
        {
            const auto probe = RayCast(
                Ray(point, direction), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(),
                std::numeric_limits<Float>::max()
            );
            SceneIntersection hit;
            for (const auto& member : group)
            {
                if (member.object == except)
                {
                    continue;
                }
                auto within = false;
                if (const auto distance =
                        member.object->findMaterialCrossing(probe, nullptr, member.material, hit, within);
                    !outOfReach(probe, distance) && dot3(direction, hit.surfaceNormal) > Zero<Float>())
                {
                    return true;
                }
            }
            return false;
        }

        // How far beyond a surface point insideAnother looks: off the surface by more than the rounding of the point
        [[nodiscard]] Float mediumNudge(const Float4& point) noexcept
        {
            constexpr auto Nudge = static_cast<Float>(1e-4);
            return Nudge * (One<Float>() + length3(point));
        }

        // The far side of a thin surface at a hit: where a ray along the normal, away from the viewer, leaves the
        // object, or where none does the hit's own back. Gives the distance to it, the largest number for the own back
        [[nodiscard]] Float farSideOf(const SceneIntersection& intersection, SceneIntersection& farSide)
        {
            const auto facesViewer = intersection.smoothedNdotI < Zero<Float4>();
            const auto N = select(facesViewer, intersection.smoothedNormal, -intersection.smoothedNormal);
            const auto probe = RayCast(
                Ray(intersection.vertex, -N), cullingOrientationToMask(Zero<Int>()),
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                std::numeric_limits<Float>::max()
            );
            auto within = false;
            const auto thickness = mediumCrossing(
                *intersection.object, ObjectGeometry::AnyMaterial, nullptr, probe, &intersection, farSide, within
            );
            if (outOfReach(probe, thickness))
            {
                farSide = intersection;
                farSide.smoothedNormal = -N;
                farSide.surfaceNormal = select(facesViewer, -intersection.surfaceNormal, intersection.surfaceNormal);
                return std::numeric_limits<Float>::max();
            }
            // a far surface that faces the viewer's side is no far side (a concave part): its own back then
            if (dot3(farSide.smoothedNormal, N) > Zero<Float>())
            {
                farSide.smoothedNormal = -farSide.smoothedNormal;
                farSide.surfaceNormal = -farSide.surfaceNormal;
            }
            return thickness;
        }

        // Moves a point of a surface along it, by the distances along two tangents: to where a ray along the normal
        // meets the object's surface there again. False where it doesn't (beyond an edge)
        [[nodiscard]] bool moveAlong(SceneIntersection& point, const Float across, const Float along)
        {
            // (what is less than the rounding of a ray's start isn't worth one)
            constexpr auto Least = static_cast<Float>(1e-4);
            const auto distance = vectorization::sqrt(across * across + along * along);
            if (distance < Least * (One<Float>() + length3(point.vertex)))
            {
                return true;
            }
            const auto start = point.vertex
                + Float4(across, along, distance, Zero<Float>()) * shading::tangentFrame(point.smoothedNormal);
            // of its crossings the first with a surface that faces the same way
            constexpr auto MostCrossings = 4;
            const auto direction = -point.smoothedNormal;
            auto remaining = distance + distance;
            auto probe =
                RayCast(Ray(start, direction), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), remaining);
            SceneIntersection crossing;
            SceneIntersection previous;
            const SceneIntersection* from = nullptr;
            for (auto crossed = 0; crossed < MostCrossings; ++crossed)
            {
                auto within = false;
                const auto way = mediumCrossing(
                    *point.object, ObjectGeometry::AnyMaterial, nullptr, probe, from, crossing, within
                );
                if (outOfReach(probe, way))
                {
                    return false;
                }
                if (dot3(crossing.surfaceNormal, point.surfaceNormal) > Zero<Float>())
                {
                    point = crossing;
                    return true;
                }
                remaining -= way;
                if (!(remaining > Zero<Float>()))
                {
                    return false;
                }
                previous = crossing;
                from = &previous;
                probe = RayCast(
                    Ray(crossing.vertex, direction), cullingOrientationToMask(Zero<Int>()),
                    Size2(reinterpret_cast<ASizeT>(crossing.object), reinterpret_cast<ASizeT>(crossing.node)),
                    remaining
                );
            }
            return false;
        }

        // How the surface goes on around the ray's hit, computed once per hit that a footprint asks for
        [[nodiscard]] const SurfaceDifferentials&
        differentialsOf(const Raytrace& raytrace, BRDFParameters& brdf) noexcept
        {
            if (!brdf.differentials)
            {
                brdf.differentials = brdf.intersection.object->differentialsAt(
                    raytrace.rayCast, raytrace.originIntersection, brdf.intersection
                );
            }
            return *brdf.differentials;
        }

        // The surface's mean curvature at the hit, seen from the side the ray comes from. A diffuse ray's hits count as
        // flat: its cone is wide already, a rough estimate, and there are the most of them (the Showcase, whose meshes
        // fetch their facets' corners for it, took 3 to 4 % more CPU time with theirs)
        [[nodiscard]] Float curvatureTowards(const Raytrace& raytrace, BRDFParameters& brdf) noexcept
        {
            if (raytrace.diffuseBounce)
            {
                return Zero<Float>();
            }
            const auto curvature = differentialsOf(raytrace, brdf).curvature;
            return x(brdf.intersection.smoothedNdotI) < Zero<Float>() ? curvature : -curvature;
        }

        // The ray's cone at its hit, worked out once per hit that asks for it: most diffuse rays' never do
        [[nodiscard]] const RayCone& coneAtHit(const Raytrace& raytrace, BRDFParameters& brdf) noexcept
        {
            if (!brdf.cone)
            {
                brdf.cone = raytrace.cone.after(brdf.viewDistance);
            }
            return *brdf.cone;
        }

        // The diameter of a cone's ellipse on the surface: the mean of its two, the longer per the ray's cosine. Not
        // the longer one: at the horizon it would take away all of what the shorter one still tells apart
        [[nodiscard]] Float widthAcross(const RayCone& cone, const Float4& direction, const Float4& normal) noexcept
        {
            constexpr auto LeastCosine = static_cast<Float>(1e-3);
            return vectorization::abs(cone.width)
                * rsqrt(max(vectorization::abs(dot3(direction, normal)), LeastCosine));
        }

        // The hit as the light finds it: on the curved surface that the smoothed normals of a coarse mesh or lathe tell
        // of, whose horizon is that surface's, so that no facet lies in its own shadow (ObjectGeometry::smoothPointAt).
        // Only its shadow rays start there, everything else at the hit. The hit itself where it lies on that surface,
        // else a copy in smooth. direction: the ray's that found it
        [[nodiscard]] const SceneIntersection&
        asLit(const SceneIntersection& hit, const Float4& direction, SceneIntersection& smooth) noexcept
        {
            SmoothPoint point;
            // (the far side of a sheet is the hit's own back: the surface bends away from it)
            if (!hit.object->smoothPointAt(hit, point) || !(dot3(point.normal, hit.surfaceNormal) > Zero<Float>()))
            {
                return hit;
            }
            smooth = hit;
            smooth.msVertex = point.msVertex;
            smooth.vertex = point.vertex;
            smooth.surfaceNormal = hit.facingAs(point.normal, direction);
            return smooth;
        }

        // Gives a point where light enters a scattering medium its material's normal, seen from straight outside
        void bendEntry(SceneIntersection& entry) noexcept
        {
            // (every object a ray hits is an ObjectShader)
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            static_cast<const ObjectShader*>(entry.object)->bendNormal(entry, -entry.surfaceNormal);
        }

        // The cone of the ray's mirror reflection
        [[nodiscard]] RayCone reflectedCone(const Raytrace& raytrace, BRDFParameters& brdf) noexcept
        {
            return raytrace.cone.hasExtent()
                       ? coneAtHit(raytrace, brdf).reflected(
                             curvatureTowards(raytrace, brdf), vectorization::abs(x(brdf.intersection.smoothedNdotI))
                         )
                       : RayCone();
        }

        // The cone of its refraction into the direction, eta the index of its side per that of the other
        [[nodiscard]] RayCone refractedCone(
            const Raytrace& raytrace, const Float eta, const Float4& refractedDirection, BRDFParameters& brdf
        ) noexcept
        {
            return raytrace.cone.hasExtent()
                       ? coneAtHit(raytrace, brdf).refracted(
                             eta, curvatureTowards(raytrace, brdf),
                             vectorization::abs(x(brdf.intersection.smoothedNdotI)),
                             vectorization::abs(dot3(refractedDirection, brdf.intersection.smoothedNormal))
                         )
                       : RayCone();
        }

        // Gives a ray its cone as its width (RayCast::width), for the cutouts on its way. The rays that show a surface
        // straight have one: the primary ones and those that smooth mirrors and glass send on. The samples of a lobe
        // are many, and the point where each lies in or out of a cutout is as good
        void takeWidth(Raytrace& raytrace) noexcept
        {
            raytrace.rayCast.width = raytrace.cone.width;
            raytrace.rayCast.spread = raytrace.cone.angle();
        }

        // The objects of the hit's scattering medium besides its own, or nullptr
        [[nodiscard]] const ObjectShader::ScatteringGroup* scatteringGroupOf(const SceneIntersection& intersection)
        {
            // every object that is shaded is an ObjectShader (Raytracer::trace); no checked cast per hit
            assert(dynamic_cast<const ObjectShader*>(intersection.object));
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            return static_cast<const ObjectShader*>(intersection.object)->getScatteringGroup(intersection.material);
        }

        // The lights' diffuse irradiance at a point of a surface as a hit seen along its normal from outside gets it
        // (SceneShader::sampleLighting: what the hit's specular lobe leaves at each light's direction): where light
        // enters a scattering medium, or on the far side of a thin translucent surface. Sets the point up as that hit.
        [[nodiscard]] spectral::SpectralVector entryIrradiance(
            SceneIntersection& entry, const Raytrace& incidentRaytrace, const Float sampleVisibilityIndex,
            const Float importance, const Float4& cutoff, const UInt_32 seed, const UInt_32 strataSeed,
            const ASizeT diffuseRays, RaytracerCache& cache, const BRDFParameters& brdf
        )
        {
            const auto& configuration = cache.configuration;
            entry.smoothedNdotI = NegativeOne<Float4>();
            entry.reflectedDirection = entry.smoothedNormal;
            auto entryRaytrace = Raytrace(
                RayCast(
                    Ray(entry.vertex, -entry.smoothedNormal), incidentRaytrace.rayCast.cullingMask, Zero<Size2>(),
                    incidentRaytrace.rayCast.maxDistance
                ),
                nullptr, incidentRaytrace.traceDepth, sampleVisibilityIndex, incidentRaytrace.spectralContext, seed
            );
            entryRaytrace.importance = importance;
            entryRaytrace.strataSeed = strataSeed;
            entryRaytrace.stratum = incidentRaytrace.stratum;
            SceneIntersection smooth;
            const auto lighting = configuration.sceneShader->sampleLighting(
                entryRaytrace, cutoff, x(brdf.surface.roughness), brdf.fresnel,
                asLit(entry, -entry.smoothedNormal, smooth), configuration.areaLightRays, Zero<ASizeT>(),
                Zero<ASizeT>(), cache.shadowCache, cache.statistics, diffuseRays
            );
            return lighting.diffuse.data;
        }

        // The indirect light of the points where light enters a scattering medium, from the irradiance records that
        // cover them and from a diffuse ray of their own where none does (a far side, which the camera doesn't see):
        // the sums over the points of their weights times the coverage, and of these times the irradiance
        struct EntryRecords
        {
            spectral::SpectralVector indirect{Zero<spectral::SpectralVector>()};
            spectral::SpectralVector covered{Zero<spectral::SpectralVector>()};
            bool any{false};
        };

        // Returns the records' coverage of the point (0 to 1)
        Float addEntryRecords(
            const SceneIntersection& entry, const spectral::SpectralVector& weight, const Raytrace& incidentRaytrace,
            const RaytracerCache& cache, EntryRecords& records
        ) noexcept
        {
            const auto* const irradianceCache = cache.irradianceCache;
            if (!irradianceCache)
            {
                return Zero<Float>();
            }
            const auto context = irradianceCache->contextIndex(incidentRaytrace.spectralContext);
            if (!irradianceCache->hasRecords(context))
            {
                return Zero<Float>();
            }
            auto irradiance = spectral::Spectrum::zero();
            const auto coverage = min(
                One<Float>(),
                irradianceCache->interpolate(context, entry.vertex, entry.smoothedNormal, irradiance) / FullCoverage
            );
            if (!(coverage > Zero<Float>()))
            {
                return Zero<Float>();
            }
            const auto share = weight * spectral::SpectralVector(coverage);
            records.indirect += irradiance.data * share;
            records.covered += share;
            records.any = true;
            return coverage;
        }

        // Adds the irradiance of an entry point's own diffuse ray for the share the records don't cover
        void addEntryRay(
            const spectral::Spectrum& irradiance, const spectral::SpectralVector& weight, const Float coverage,
            EntryRecords& records
        ) noexcept
        {
            const auto share = weight * spectral::SpectralVector(One<Float>() - coverage);
            records.indirect += irradiance.data * share;
            records.covered += share;
            records.any = true;
        }

        // Hands the entry points' indirect light to the hit's diffuse rays (BRDFParameters::entryIndirect); weights:
        // the sum of all the points' weights
        void applyEntryRecords(
            const EntryRecords& records, const spectral::SpectralVector& weights, BRDFParameters& brdf
        ) noexcept
        {
            if (!records.any)
            {
                return;
            }
            const auto found = weights > Zero<spectral::SpectralVector>();
            const auto divisor = select(found, weights, One<spectral::SpectralVector>());
            brdf.entryIndirect = select(found, records.indirect / divisor, Zero<spectral::SpectralVector>());
            brdf.entryCoverage = select(found, records.covered / divisor, Zero<spectral::SpectralVector>());
            brdf.entriesCovered = true;
        }

        // The irradiance a hit's diffuse rays (or records) bring, with the indirect light of a scattering medium's
        // entry points in place of the hit's own where records cover them
        [[nodiscard]] spectral::Spectrum withEntryRecords(
            const spectral::Spectrum& irradiance, const BRDFParameters& brdf
        ) noexcept
        {
            if (!brdf.entriesCovered)
            {
                return irradiance;
            }
            return spectral::Spectrum{
                negativeMultiplyAdd(irradiance.data, brdf.entryCoverage, irradiance.data) + brdf.entryIndirect
            };
        }

        // The highlight of an area light that a glossy ray found at its emitter (toPoint from the intersection),
        // against the light's shadow rays (multiple importance sampling): the light's radiance as the shadow rays
        // take it times the BRDF per density of the VNDF samples, F * G2 / G1(V), weighed by the power heuristic. The
        // ray's terms come from the lanes of its block: reflectance is F, its microfacet's Fresnel reflectance of the
        // specular lobe (as for the shadow rays' part) with the multiple scattering between the microfacets
        // compensated, masking is G2 / G1(V) and glossyPdf the density of its direction.
        spectral::SpectralVector weighedEmitterHighlight(
            const SceneShader::LightPointSampler& lightSampler, const Float4& toPoint,
            const spectral::SpectralVector& reflectance, const Float masking, const Float glossyPdf,
            const ASizeT glossyRays, const ASizeT lightSamples
        ) noexcept
        {
            const auto [emits, pdf, radiance] = SceneShader::lightPointDensity(lightSampler, toPoint);
            if (!emits)
            {
                return Zero<spectral::SpectralVector>();
            }
            const auto weight = powerHeuristic(
                static_cast<Float>(glossyRays), glossyPdf, static_cast<Float>(lightSamples), pdf
            );
            return radiance.data * reflectance * spectral::SpectralVector(masking * weight);
        }

        // The emittance of a photometric light's opening towards where the ray comes from: its profile's radiance
        // there (PhotometricLightGeometry::radianceFactor). Not inlined into Raytracer::trace, which every hit runs
        // and few take this in: inlined, the Lighting scene, none of whose hits do, took 1 to 2 % more CPU time (paired
        // runs), with it out of line none
        ARCH_NOINLINE spectral::Spectrum openingEmittance(
            const spectral::Spectrum& emittance, const LightInfo& light, const Float4& rayDirection
        ) noexcept
        {
            return emittance * spectral::SpectralVector(light.photometric->shownFactor(-rayDirection));
        }

        // The emittance of the glowing object of a light with a LightSurface at a point of it, towards a ray's
        // origin: its image's factor there, what its honeycomb lets pass. Not inlined either
        ARCH_NOINLINE spectral::Spectrum surfaceEmittance(
            const spectral::Spectrum& emittance, const LightInfo& light, const Float4& vertex,
            const Float4& rayDirection, const SpectralContext& spectralContext
        ) noexcept
        {
            return emittance
                * SceneShader::surfaceShare(light, vertex - light.position, -rayDirection, spectralContext);
        }
    }

    // What the kept contexts were built for
    struct Raytracer::KeptContexts
    {
        std::vector<SpectralContext, AlignedAllocator<SpectralContext>> contexts;
        const SceneShader* sceneShader;
        Size2::ValueType subSamplesCount;
        ASizeT perSubSample;
        ASizeT rounds;
        bool samplesFog;
    };

    Raytracer::Raytracer()
        : runId(0), workerThread([this](const std::stop_token& stopToken) { workerLoop(stopToken); })
    {
    }

    Raytracer::~Raytracer()
    {
        stop();
    }

    void Raytracer::stop()
    {
        if (workerThread.joinable())
        {
            workerThread.request_stop();
            workAvailable.notify_all();
            workerThread.join();
        }
    }

    void Raytracer::enqueueWork(std::function<void()> work)
    {
        std::lock_guard lock(mutex);
        pendingWork = std::move(work);
    }

    std::shared_ptr<const RenderProgress> Raytracer::getProgress()
    {
        std::lock_guard lock(mutex);
        return progress;
    }

    void Raytracer::logFramePart(const char* const part, const std::chrono::steady_clock::time_point started) const
    {
        if (!running.logPassLoad)
        {
            return;
        }
        const auto milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count();
        Log.info([part, milliseconds] { return std::string("Frame ") + part + ": " + std::to_string(milliseconds) + " ms"; });
    }

    HDRImage& Raytracer::frameImage(const ASizeT index, const Size2& resolution)
    {
        auto& image = frameImages[index];
        if (!image || x(image->getResolution()) != x(resolution) || y(image->getResolution()) != y(resolution))
        {
            image = std::make_unique<HDRImage>(resolution);
        }
        // as the frame before left it: the first round starts each pixel's sums at 0 (traceFirstRound)
        return *image;
    }

    void Raytracer::takeOutputBuffers()
    {
        const auto resolution = running.resolution;
        const auto pixels = x(resolution) * y(resolution);
        const auto ofResolution = [&resolution](const RaytraceOutput& set) noexcept
        {
            return x(set.image->getResolution()) == x(resolution) && y(set.image->getResolution()) == y(resolution);
        };
        // nobody but the list holds it: no observer, no progress, no render
        const auto isFree = [](const RaytraceOutput& set) noexcept
        {
            return set.image.use_count() == 1 && set.depthMap.use_count() == 1 && set.timingMap.use_count() == 1
                && set.passIndexMap.use_count() == 1 && (!set.spectralImage || set.spectralImage.use_count() == 1);
        };
        std::erase_if(outputSets, [&ofResolution](const RaytraceOutput& set) { return !ofResolution(set); });

        if (const auto free = std::ranges::find_if(outputSets, isFree); free != outputSets.end())
        {
            auto& set = *free;
            // as the render before left them: the first round starts each pixel's sums at 0 (traceFirstRound) and
            // writes every pixel of the maps
            if (running.spectralOutput && !set.spectralImage)
            {
                set.spectralImage = std::make_shared<SpectralImage>(resolution);
            }
            running.image = set.image;
            running.depthMap = set.depthMap;
            running.timingMap = set.timingMap;
            running.passIndexMap = set.passIndexMap;
            running.spectralImage = running.spectralOutput ? set.spectralImage : nullptr;
            if (running.spectralImage)
            {
                running.spectralImage->setSensor(running.sensor);
            }
            return;
        }

        running.image = std::make_shared<HDRImage>(resolution);
        running.depthMap = std::make_shared<HDRImage>(resolution);
        running.timingMap = std::make_shared<HDRImage>(resolution);
        running.passIndexMap = std::make_shared<PassIndexMap>(resolution);
        running.spectralImage =
            running.spectralOutput ? std::make_shared<SpectralImage>(resolution, running.sensor) : nullptr;
        if (pixels <= MaxRecycledPixels && outputSets.size() < MaxOutputSets)
        {
            auto& set = outputSets.emplace_back();
            set.image = running.image;
            set.depthMap = running.depthMap;
            set.timingMap = running.timingMap;
            set.passIndexMap = running.passIndexMap;
            set.spectralImage = running.spectralImage;
        }
    }

    void Raytracer::workerLoop(const std::stop_token& stopToken)
    {
        while (!stopToken.stop_requested())
        {
            {
                std::unique_lock lock(mutex);
                workAvailable.wait(lock, stopToken, [this]
                {
                    return current.runId != running.runId;
                });
            }
            if (stopToken.stop_requested()) break;

            {
                // the work and the render request together: work enqueued after them comes with a later request,
                // which runs it (taken apart, a request made during the work would run without it and leave it pending)
                std::function<void()> work;
                {
                    std::lock_guard lock(mutex);
                    work = std::move(pendingWork);
                    pendingWork = nullptr;
                    running = current;
                    if (running.sensor && running.sensor->getRange().isThermal())
                    {
                        // heat comes from surfaces alone: no lights to send rays or photons to but for their warmth,
                        // and a clamp would cool what mirrors a flame
                        running.warmingLightRays = running.areaLightRays;
                        running.areaLightRays = Zero<ASizeT>();
                        running.causticPhotons = Zero<ASizeT>();
                        running.glossyClamp = Zero<Float>();
                        running.regularizePaths = false;
                    }
                    // work changes the scene, a sensor the wavelengths. A render that doesn't keep the records may
                    // be cancelled before it has its own: they stay outdated until one has got that far
                    const auto sameScene = !recordsStale && !work && running.sensor == keptSensor;
                    keepsRecords = sameScene && !recordsOutdated;
                    keepsCaustics = sameScene && !causticsOutdated;
                    keepsContexts = sameScene && !contextsOutdated;
                    contextsOutdated = !keepsContexts;
                    recordsStale = false;
                    recordsOutdated = !keepsRecords;
                    causticsOutdated = !keepsCaustics;
                    keptSensor = running.sensor;
                }
                if (work) work();
            }
            {
                const auto started = std::chrono::steady_clock::now();
                takeOutputBuffers();
                logFramePart("buffers", started);
            }
            startProgress();

            LARGE_INTEGER frequency, start, stop;
            QueryPerformanceFrequency(&frequency);

            Log.info([id = running.runId, rx = x(running.resolution), ry = y(running.resolution)]
            {
                return "Raytrace " + std::to_string(id) + " (" + std::to_string(rx) + "x" + std::to_string(ry) + "):";
            });

            QueryPerformanceCounter(&start);
            const auto completed = trace(stopToken);
            QueryPerformanceCounter(&stop);
            previousCancelled = !completed;

            const auto timeDuration = stop.QuadPart - start.QuadPart;
            const auto timeFrequency = frequency.QuadPart;
            running.durationSeconds = convert<Float_64>(timeDuration) / convert<Float_64>(timeFrequency);
            if (!completed && stopToken.stop_requested())
            {
                // stop() ended it (the app closes): nobody gets its image
                Log.info([id = running.runId, d = running.durationSeconds]
                {
                    return "Raytrace " + std::to_string(id) + " stopped after " + std::to_string(d) + "s";
                });
                break;
            }
            if (!completed)
            {
                // a newer request stopped it: its image is unfinished, nobody gets it; the newer one is next
                auto newest = std::chrono::steady_clock::time_point();
                {
                    std::lock_guard lock(mutex);
                    newest = requested;
                }
                const auto reaction =
                    std::chrono::duration<Float_64>(std::chrono::steady_clock::now() - newest).count();
                Log.info([id = running.runId, d = running.durationSeconds, reaction]
                {
                    return "Raytrace " + std::to_string(id) + " cancelled after " + std::to_string(d) + "s, "
                        + std::to_string(reaction) + "s after the newer request";
                });
                continue;
            }
            Log.info([d = running.durationSeconds] { return "Duration: " + std::to_string(d) + "s"; });

            running.observer->notifyUpdate(running);
        }
    }

    ASizeT Raytracer::trigger(const RaytraceParameters& parameters)
    {
        assert(parameters.observer);
        assert(parameters.camera);
        assert(parameters.sceneShader);

        const auto newRunId = ++runId;
        {
            const auto samplingResolution =
                max(One<Size2>(), convert<Size2>(convert<Float4>(parameters.resolution) * parameters.samplingFactor));
            std::lock_guard lock(mutex);

            if (!parameters.keepIrradianceRecords || pendingWork || parameters.sensor != current.sensor
                || parameters.causticPhotons != current.causticPhotons)
            {
                causticsRunId = newRunId;
            }

            // build raytrace configuration
            current = parameters;
            recordsStale = recordsStale || !parameters.keepIrradianceRecords;
            current.maxDistance =
                select(parameters.maxDistance > Zero<Float>(), parameters.maxDistance,
                       std::numeric_limits<Float>::max());
            current.resolution = max(One<Size2>(), samplingResolution);
            current.state = false;
            current.runId = newRunId;
            requested = std::chrono::steady_clock::now();
        }
        workAvailable.notify_one();
        return newRunId;
    }

    namespace
    {
        [[nodiscard]] Int_64 perPixelTiming() noexcept
        {
            LARGE_INTEGER start;
            QueryPerformanceCounter(&start);
            return start.QuadPart;
        }

        // Timing for each pixel: Read end-time and calculate differences
        Float4 perPixelTiming(const Int_64 start) noexcept
        {
            LARGE_INTEGER stop;
            QueryPerformanceCounter(&stop);
            const auto timeStop = stop.QuadPart;
            return Float4(vectorization::log(convert<Float4::ValueType>(timeStop - start + Int_64{1})));
        }

        using SpectralContexts = std::vector<SpectralContext, AlignedAllocator<SpectralContext>>;

        // The hero wavelengths a sub-sample takes, one per pixel in turn: with fewer sub-samples than a context has
        // wavelengths (spectral::SPECTRAL_SAMPLES), so many that a pixel's neighbourhood takes them all, where the
        // image is denoised (the denoiser averages them; elsewhere their dither would show on saturated colours);
        // otherwise one
        [[nodiscard]] ASizeT contextsPerSubSample(const Size2::ValueType subSamplesCount, const bool denoised) noexcept
        {
            assert(subSamplesCount >= spectral::SPECTRAL_SAMPLES || spectral::SPECTRAL_SAMPLES % subSamplesCount == 0);
            return denoised && subSamplesCount < spectral::SPECTRAL_SAMPLES
                       ? spectral::SPECTRAL_SAMPLES / subSamplesCount
                       : One<ASizeT>();
        }

        // Every ray of a path keeps the hero wavelength of its primary ray, which depends on the pixel sub-sample and,
        // with perSubSample contexts per sub-sample, on the pixel (pixelContext). So a frame needs one SpectralContext
        // per sub-sample and pixel context, shared by all pixels, and per round of adaptive sampling: round 0 at the
        // centers of the strata, the further rounds shifted within them (by the golden ratio's fraction from round to
        // round). The strata divide one wavelength step (DELTA_LAMBDA, or a step of the sensor's range): a context's 8
        // wavelengths lie a step apart, so that strata of the whole visible range would give 1, 2, 4 or 8 sub-samples
        // the same 8 wavelengths, and strata of the sub-samples alone would give every pixel the same 8 or 32 (a fixed
        // quadrature that shifts saturated colours). Context round * subSamplesCount * perSubSample + s * perSubSample
        // + c is the sub-sample s's context c. Each wavelength stands for a tent TentStrata strata wide to either side,
        // at most a step (SpectralContext::bandwidth, its half-width: a full render's 11.1 nm, a preview's 12.5, a
        // single stratum's 50): a lamp's line lights the strata whose wavelengths lie within the half-width of it, each
        // by its distance. The tents of the strata's lattice sum to the same everywhere and reproduce it linearly
        // (CumulativeSpectrum::meanAt), so every pixel sees all of the line's light, to first order at the line's own
        // wavelength: a green laser's xy within +0.003 and -0.004 of its exact integral over a full render's nine
        // sub-samples, +0.004 and -0.005 over a preview's eight pixel contexts, sodium's within 0.002. Boxes of three
        // strata saw the line at the mean of the strata they covered (the laser at +0.008 and -0.007), a preview's 50
        // nm boxes at the sub-sample's (the laser at +0.013 and -0.038 and 9 % dark, sodium's x at -0.017). Tents of
        // one stratum would leave the line in fewer strata: in a preview in fewer pixels (dots the denoiser keeps), in
        // a full render with more noise (a box of one stratum each had 1.1 to 2.6 times the noise in the Lamps scene's
        // line niches). In a preview the line lies in about four of the eight pixel contexts, so the irradiance records
        // keep their contexts apart there (IrradianceCache::separatesContexts).
        [[nodiscard]] SpectralContexts createSpectralContexts(
            const SceneShader& sceneShader, const Size2::ValueType subSamplesCount, const ASizeT perSubSample,
            const ASizeT rounds, const spectral::SensorResponse* const sensor, const bool samplesFog
        )
        {
            const auto range = sensor ? sensor->getRange() : spectral::WavelengthRange();
            constexpr auto GoldenRatioFraction = static_cast<Float>(0.6180339887);
            const auto strata = subSamplesCount * perSubSample;
            if (range.isThermal())
            {
                // all alike (WavelengthRange::heroAt); their light's context is built once
                const auto heat = sceneShader.createSpectralContext(range.heroAt(Half<Float>()), range.step(), sensor);
                return SpectralContexts(strata * (rounds + One<ASizeT>()), heat);
            }
            constexpr auto TentStrata = static_cast<Float>(2);
            // To a sensor of one channel a line has no hue that wider tents would shift: where the pixels take the
            // contexts in turn, each wavelength stands for a whole step, so that every pixel has all of the line's
            // light. (By the narrow tents, half of a preview's pixels had an 850 nm illuminator's and half had not: on
            // walls the denoiser evens that out, on small round things, whose normals keep it from their neighbours,
            // it stood as a pattern)
            const auto greyPixels =
                sensor && sensor->getChannelCount() == One<ASizeT>() && perSubSample > One<ASizeT>();
            const auto bandwidth =
                greyPixels ? range.step() : range.step() * min(One<Float>(), TentStrata / static_cast<Float>(strata));
            auto unsampledFog = std::optional<UnsampledFogLights>();
            if (!samplesFog && sceneShader.getFog())
            {
                unsampledFog.emplace(sceneShader.getLights(), sceneShader.getGlows());
            }
            // Each by a thread of its own: a context depends on nothing but its wavelengths, and with hundreds of lights
            // in a fog (their lanes, their tree, the fog's lights) one takes milliseconds. One after the other, the
            // Procedural scene's 8 took 65 ms of every frame, Halloween's 17, the Cornell box's 2.7
            const auto count = strata * (rounds + One<ASizeT>());
            auto built = std::vector<std::optional<SpectralContext>>(count);
#pragma omp parallel for schedule(dynamic, 1)
            for (int i = 0; i < static_cast<int>(count); ++i)
            {
                const auto index = static_cast<ASizeT>(i);
                const auto round = index / strata;
                const auto stratum = index % strata;
                const auto shift = round == Zero<ASizeT>()
                                       ? Half<Float>()
                                       : fract(Half<Float>() + GoldenRatioFraction * static_cast<Float>(round));
                const auto heroLambda =
                    range.heroAt((static_cast<Float>(stratum) + shift) / static_cast<Float>(strata));
                built[index].emplace(sceneShader.createSpectralContext(
                    heroLambda, bandwidth, sensor, unsampledFog ? &*unsampledFog : nullptr
                ));
            }
            auto contexts = SpectralContexts();
            contexts.reserve(count);
            for (auto& context : built)
            {
                contexts.push_back(std::move(*context));
            }
            return contexts;
        }

        // Whether a context's narrow tents carry a lamp's line in a few strata (SpectralContext::lineConcentration): a
        // full render's or a preview's with a banded light
        [[nodiscard]] bool concentratesLines(const SpectralContexts& contexts) noexcept
        {
            return std::ranges::any_of(
                contexts, [](const SpectralContext& context) { return context.lineConcentration > One<Float>(); }
            );
        }

        // adaptive sampling judges a pixel by the spread of its sub-samples, which needs a few of them
        constexpr Size2::ValueType AdaptiveSubSamples = 4;

        // Through a lens: the pixels of its blur's diameter per primary ray that a pixel takes where what it sees lies
        // out of focus (RaytraceBaseParameters::dofPrimaryRays), in previews and full renders alike
        constexpr auto BlurPerPrimaryRay = static_cast<Float>(2);

        // The primary rays of a pixel whose blur is that wide: one per BlurPerPrimaryRay, at most `most`, in whole
        // rounds over the pixel's sub-samples (each of which takes as many), and at least one round
        [[nodiscard]] Size2::ValueType primaryRaysOfBlur(
            const Float blurDiameter, const ASizeT most, const Size2::ValueType subSamples
        ) noexcept
        {
            // (a blur that is no number takes one)
            const auto rays = std::ceil(blurDiameter / BlurPerPrimaryRay);
            const auto asked = rays > One<Float>()
                                   ? static_cast<Size2::ValueType>(
                                         min(rays, static_cast<Float>(max(most, One<ASizeT>())))
                                     )
                                   : One<Size2::ValueType>();
            const auto rounds = (asked + subSamples - One<Size2::ValueType>()) / subSamples;
            const auto mostRounds = static_cast<Size2::ValueType>(most) / subSamples;
            return max(min(rounds, mostRounds), One<Size2::ValueType>()) * subSamples;
        }

        // With lines in a few sub-samples (concentratesLines), the first round's error pairs a pixel's sub-samples with
        // those of the pixel this many columns on in its tile row (SubSampleSpread::pairedError): not a neighbour
        // (AdaptiveRounds takes the 3 x 3 around a pixel), so that a pixel's own samples don't decide its rounds
        constexpr ASizeT PairedColumns = 2;

        // A render after a cancelled one renders one of this many tiles before a newer request can stop it
        constexpr ASizeT ProtectedTilesShare = 4;

        // Distribution ray tracing samples (glossy reflections, area lights, diffuse rays); Whitted ray tracing
        // doesn't: nothing to sample adaptively, nothing to denoise
        [[nodiscard]] bool isDistributed(const RaytraceConfiguration& configuration) noexcept
        {
            return configuration.glossySamples > Zero<ASizeT>() || configuration.areaLightRays > Zero<ASizeT>()
                || configuration.diffuseSamples > Zero<ASizeT>() || configuration.subsurfaceSamples > Zero<ASizeT>();
        }

        // The tiles of the image in the order of a spiral from its center, each to the next free thread of the
        // enclosing parallel region (their cost is uneven) and with a fresh shadow cache, so that a tile traces the
        // same way whichever thread takes it. traceTile tells whether it wrote the tile's pixels (the progress then
        // counts the tile as rendered once more). A thread that finds no tile left doesn't wait for the others. Once
        // cancelled() holds (a newer request stopped the render), the threads leave the remaining tiles.
        template <typename Cancelled, typename TraceTile>
        void forEachTile(
            const ImageTiles& tiles, RaytracerCache& cache, RenderProgress& progress, const Cancelled& cancelled,
            const TraceTile& traceTile
        ) noexcept
        {
#pragma omp for schedule(dynamic, 1) nowait
            for (int position = Zero<int>(); position < tiles.count(); ++position)
            {
                if (cancelled())
                {
                    continue;
                }
                cache.resetShadowCache();
                const auto tile = tiles.spiralTile(position);
                if (const auto start = tiles.startOf(tile); traceTile(start, tiles.extentOf(start)))
                {
                    progress.tileRendered(tile);
                }
                else
                {
                    progress.advance(One<ASizeT>());
                }
            }
        }
    }

    void Raytracer::startProgress()
    {
        // (tiles show of the cancellable renders only; a thermal camera's contexts are all alike)
        const auto contexts = contextsPerSubSample(
            PixelRays(running).pixelSubSamplesCount(), running.denoise && isDistributed(running)
        );
        const auto isThermal = running.sensor && running.sensor->getRange().isThermal();
        shownTiles = running.cancellable && contexts > One<ASizeT>() && !isThermal
            ? std::make_shared<HDRImage>(running.resolution)
            : nullptr;
        auto runProgress = std::make_shared<RenderProgress>(
            running.runId, shownTiles ? shownTiles : running.image, ImageTiles(running.resolution, running.tileSize),
            running.cancellable
        );
        std::lock_guard lock(mutex);
        progress = std::move(runProgress);
    }

    // What the passes of a frame share: the pixels' rays and tiles, the hero wavelengths, the irradiance cache, the
    // adaptive sampling's errors and the denoiser's guides, and the run's progress
    struct Raytracer::Frame
    {
        RenderProgress& progress;
        // the run of the newest request, and of the newest one that needs other photons (Raytracer::causticsRunId)
        const std::atomic<ASizeT>& newestRunId;
        const std::atomic<ASizeT>& newestCausticsRunId;
        // whether a newer request stops this run (RaytraceParameters::cancellable), or when it does from
        // (cancellableAfter)
        bool cancellable;
        std::chrono::steady_clock::time_point slowFrom;
        // the worker's: stop() ends any run at its next tile or record (the app closing doesn't wait for a full
        // render: it took up to its end, minutes)
        std::stop_token stopToken;
        ASizeT runId;
        // the tiles the run renders before a newer request can stop it: none, or after a cancelled run and where
        // the parameters ask for it (RaytraceParameters::centerFirst) the first quarter of the spiral (the middle of
        // the image), so that requests in a row, each stopping the one before it (a camera key held), don't keep
        // every render from showing anything
        ASizeT protectedTiles;
        PixelRays rays;
        ImageTiles tiles;
        Size2::ValueType subSamplesCount;
        // the further rounds of adaptive sampling a pixel takes at most; 0 for Whitted ray tracing and with too few
        // sub-samples to judge a pixel by their spread (against the noise of the distribution ray tracing)
        ASizeT adaptiveRounds;
        bool denoising;
        // whether the denoiser keeps the moments of the sub-samples (below)
        bool subSampleMoments;
        // the sub-sample whose hit names the pixel's object in the pass index map: the middle one (the center one for
        // an odd number of sub-samples per row)
        UInt_32 passIndexSubSample;
        ASizeT perSubSample;
        SpectralContexts& spectralContexts;
        // the pixel contexts whose dither of a lamp's lines the denoiser takes out of its first pass's luminance
        // (ATrousDenoiser::denoise): a sub-sample's, where their tents hold lines; else 1
        ASizeT lineContexts;
        // whether the first round's error pairs the pixels' sub-samples (PairedColumns): with lines in a few
        // sub-samples and adaptive sampling
        bool pairedErrors;
        // the raytracer's, kept between frames; null without irradiance caching
        IrradianceCache* irradianceCache{};
        AdaptiveRounds adaptive;
        // the denoiser's guides per pixel, summed over the hits of its first round's sub-samples: normal (x, y, z) and
        // depth (w), albedo (x, y, z) and the number of hits (w); and with several sub-samples, the moments of their
        // compressed luminance for the variance of the pixel's mean (count, sum, sum of squares), every round's
        HDRImage& guides;
        HDRImage& albedos;
        HDRImage& moments;
        // per pixel the widest blur that the primary rays of a denoised preview saw (Raytracer::lensBlurs), or null
        std::vector<Float>* lensBlurs{};
        // the pixels' spectra in their bins, where the parameters ask for them (RaytraceParameters::spectralOutput)
        SpectralImage* spectralImage;
        // the light the fog scatters towards the pixels' primary rays, filtered apart from the image; null without fog
        // or denoising
        FogImage* fogImage;
        // what the tiles show in place of the image (Raytracer::shownTiles), or null
        HDRImage* shownTiles;
        // what the camera is in (no light but heat comes to a thermal one: water and glass are walls to it)
        ViewMedium viewMedium;

        Frame(
            Raytracer& raytracer, const RaytraceConfiguration& configuration, RenderProgress& progressIn,
            const bool afterCancelledRun, std::stop_token stopTokenIn
        )
            : progress(progressIn), newestRunId(raytracer.runId), newestCausticsRunId(raytracer.causticsRunId),
              cancellable(configuration.cancellable), slowFrom(slowTimeOf(configuration)),
              stopToken(std::move(stopTokenIn)), runId(configuration.runId),
              protectedTiles(
                  afterCancelledRun && configuration.centerFirst
                      ? (static_cast<ASizeT>(progressIn.tiles().count()) + ProtectedTilesShare - One<ASizeT>())
                      / ProtectedTilesShare
                      : Zero<ASizeT>()
              ),
              rays(configuration), tiles(configuration.resolution, configuration.tileSize),
              subSamplesCount(rays.pixelSubSamplesCount()),
              adaptiveRounds(
                  subSamplesCount >= AdaptiveSubSamples && isDistributed(configuration)
                      ? configuration.adaptiveRounds
                      : Zero<ASizeT>()
              ),
              denoising(configuration.denoise && isDistributed(configuration)),
              subSampleMoments(denoising && subSamplesCount > One<Size2::ValueType>()),
              passIndexSubSample(static_cast<UInt_32>(subSamplesCount / 2)),
              perSubSample(contextsPerSubSample(subSamplesCount, denoising)),
              spectralContexts(contextsOf(raytracer, configuration, subSamplesCount, perSubSample, adaptiveRounds)),
              lineContexts(
                  perSubSample > One<ASizeT>() && concentratesLines(spectralContexts) ? perSubSample : One<ASizeT>()
              ),
              pairedErrors(adaptiveRounds > Zero<ASizeT>() && concentratesLines(spectralContexts)),
              adaptive(adaptiveRounds > Zero<ASizeT>() ? configuration.image->getResolution() : Zero<Size2>()),
              guides(raytracer.frameImage(0, denoising ? configuration.image->getResolution() : Zero<Size2>())),
              albedos(raytracer.frameImage(1, denoising ? configuration.image->getResolution() : Zero<Size2>())),
              moments(raytracer.frameImage(
                  2, subSampleMoments ? configuration.image->getResolution() : Zero<Size2>()
              )),
              spectralImage(configuration.spectralImage.get()),
              fogImage(
                  denoising && configuration.sceneShader->getFog() && !spectralContexts.front().heat
                      ? &raytracer.fogImage
                      : nullptr
              ),
              shownTiles(raytracer.shownTiles.get())
        {
            if (fogImage)
            {
                fogImage->prepare(configuration.image->getResolution(), spectralImage != nullptr);
            }
            if (!spectralContexts.front().heat)
            {
                viewMedium = ViewMedium::around(*configuration.sceneShader, view().eye);
            }
        }

        // The frame's spectral contexts: those of the render before where nothing but the view changed since
        // (Raytracer::keepsContexts: they are 1.7 to 1.9 ms of the check scenes' frames, 8 of Halloween's and 13 of the
        // Procedural scene's), else new ones, which the raytracer keeps
        [[nodiscard]] static SpectralContexts& contextsOf(
            Raytracer& raytracer, const RaytraceConfiguration& configuration, const Size2::ValueType subSamplesCount,
            const ASizeT perSubSample, const ASizeT rounds
        )
        {
            const auto samplesFog = configuration.fogSamples > Zero<ASizeT>();
            auto& kept = raytracer.keptContexts;
            if (!raytracer.keepsContexts || !kept || kept->sceneShader != configuration.sceneShader
                || kept->subSamplesCount != subSamplesCount || kept->perSubSample != perSubSample
                || kept->rounds != rounds || kept->samplesFog != samplesFog)
            {
                kept.reset();
                kept = std::make_unique<KeptContexts>(KeptContexts{
                    createSpectralContexts(
                        *configuration.sceneShader, subSamplesCount, perSubSample, rounds, configuration.sensor.get(),
                        samplesFog
                    ),
                    configuration.sceneShader, subSamplesCount, perSubSample, rounds, samplesFog
                });
                raytracer.contextsOutdated = false;
            }
            return kept->contexts;
        }

        // A primary ray's light as it comes to the camera, through what that is in
        [[nodiscard]] spectral::Spectrum
        seen(const IlluminatedIntersection& hit, const SpectralContext& context) const noexcept
        {
            return viewMedium.getObject() ? hit.color * viewMedium.passing(x(hit.depth), context) : hit.color;
        }

        // When a run that starts now has taken longer than cancellableAfter
        [[nodiscard]] static std::chrono::steady_clock::time_point
        slowTimeOf(const RaytraceConfiguration& configuration) noexcept
        {
            using Clock = std::chrono::steady_clock;
            const auto limit = std::chrono::duration<Float_64>(configuration.cancellableAfter);
            return limit.count() > 0.0 ? Clock::now() + std::chrono::duration_cast<Clock::duration>(limit)
                                       : Clock::time_point::max();
        }

        // Where the image's center looks from, and the angle between neighbouring pixels' rays there
        struct View
        {
            Float4 eye;
            Float pixelAngle;
        };
        [[nodiscard]] View view() const noexcept
        {
            const auto resolution = progress.image()->getResolution();
            const auto centerXYf = convert<Float4>(Size2(x(resolution) / 2, y(resolution) / 2));
            const auto rightXYf = centerXYf + OneX<Float4>();
            const auto rightRay =
                rays.setupRayOfSampleInPixel(0, rays.pixelNearTopLeft(rightXYf), rays.pixelFarTopLeft(rightXYf));
            const auto centerRay =
                rays.setupRayOfSampleInPixel(0, rays.pixelNearTopLeft(centerXYf), rays.pixelFarTopLeft(centerXYf));
            return {centerRay.origin, length3(rightRay.direction - centerRay.direction)};
        }

        // A primary ray's dither of its samples in the fog, by Roberts' R2 sequence over the pixels
        [[nodiscard]] static PrimaryFog primaryFog(const Size2& pixel) noexcept
        {
            auto fog = PrimaryFog();
            constexpr auto First = static_cast<Float>(0.7548776662);
            constexpr auto Second = static_cast<Float>(0.5698402910);
            const auto column = static_cast<Float>(x(pixel));
            const auto row = static_cast<Float>(y(pixel));
            const auto place = column * First + row * Second;
            fog.shift = place - std::floor(place);
            const auto pick = column * Second + row * First;
            fog.pickShift = pick - std::floor(pick);
            return fog;
        }

        void addFog(const ASizeT imageIndex, const PrimaryFog& fog, const SpectralContext& context) noexcept
        {
            fogImage->add(
                imageIndex, context.signal.displayOf(fog.light).value, fog.light.data, fog.expected, fog.depth
            );
        }

        // Whether a newer request or stop() stopped the render: its threads then leave the remaining records and tiles
        [[nodiscard]] bool cancelled() const noexcept
        {
            return stopToken.stop_requested()
                || (newestRunId.load(std::memory_order_relaxed) != runId && progress.tilesRendered() >= protectedTiles
                    && (cancellable || isSlow()));
        }

        // The same during the photons' pass: only a request that needs other photons stops them, also before the
        // protected tiles once the run is slow (millions of photons take seconds, in which no tile shows)
        [[nodiscard]] bool causticsCancelled() const noexcept
        {
            return stopToken.stop_requested()
                || (newestCausticsRunId.load(std::memory_order_relaxed) > runId
                    && ((cancellable && protectedTiles == Zero<ASizeT>()) || isSlow()));
        }

        [[nodiscard]] bool isSlow() const noexcept
        {
            return std::chrono::steady_clock::now() > slowFrom;
        }

        // The tile's pixels are traced: they show without the pattern of their contexts, where they have one
        void showTile(const HDRImage& image, const Size2& tileStart, const Size2& tileExtent) const noexcept
        {
            if (shownTiles)
            {
                evenPixelContexts(image, guides, albedos, tileStart, tileExtent, perSubSample, *shownTiles);
            }
        }

        void addMoments(const ASizeT imageIndex, const Float4& rgb) noexcept
        {
            const auto l = ATrousDenoiser::compressedLuminance(rgb);
            moments[imageIndex] += Float4(One<Float>(), l, l * l, Zero<Float>());
        }
    };

    /**
     * Shoots the primary rays. It's better to not unproject every camera-pixel, but only the four corners. So we only
     * have to bi-linear interpolate between the corner directions while iterating. This eliminates many expensive
     * transformations and other calculations.
     *
     * The frame's passes, each done before the next begins: the irradiance records (level by level: a level sees only
     * the coarser ones), every pixel's first round, the further rounds where the pixels' neighbours spread (they need
     * the neighbours' first round), the denoising. A newer request stops a cancellable render between two tiles or
     * records, stop() any render: the rest of its passes is left, and it returns false (its image is unfinished).
     */
    bool Raytracer::trace(const std::stop_token& stopToken)
    {
        // the specular lobes' albedo tables and the RGB colours' spectra, computed in parallel on their first use: not
        // inside the parallel regions
        (void)brdf::SpecularAlbedo::tables();
        (void)spectral::SigmoidTable::tables();
        const auto traceLoad = PassLoad("trace", running.logPassLoad);

        // (the frame's set-up: above all its spectral contexts, each with the lights' spectra, the point lights' lanes
        // and tree and the fog's lights)
        const auto frameStarted = std::chrono::steady_clock::now();
        auto frame = Frame(*this, running, *progress, previousCancelled, stopToken);
        logFramePart("set-up", frameStarted);
        setUpCausticNets(frame);
        traceCaustics(frame);
        if (!frame.cancelled())
        {
            traceIrradianceRecords(frame);
        }
        if (!frame.cancelled())
        {
            tracePixels(frame);
        }
        if (!frame.cancelled())
        {
            denoise(frame);
        }
        if (!frame.cancelled())
        {
            diffract(frame);
        }
        if (causticNets)
        {
            Log.info([tiles = causticNets->tileCount(), patches = causticNets->patchCount()]
            {
                return "Nets of light: " + std::to_string(tiles) + " tiles by " + std::to_string(patches)
                    + " patches of waves";
            });
        }
        const auto completed = !frame.cancelled();
        // a large frame's sums go with the frame
        for (auto& image : frameImages)
        {
            if (x(image->getResolution()) * y(image->getResolution()) > MaxRecycledPixels)
            {
                image = std::make_unique<HDRImage>(Zero<Size2>());
            }
        }

        if (x(fogImage.getResolution()) * y(fogImage.getResolution()) > MaxRecycledPixels)
        {
            fogImage = FogImage();
        }

        running.state = running.runId == runId.load();
        // a render that was stopped hands its maps to nobody
        if (completed && !running.rawMaps)
        {
            const auto started = std::chrono::steady_clock::now();
            running.timingMap->normalizeEachChannel();
            running.depthMap->normalizeEachChannel();
            logFramePart("maps", started);
        }
        frame.progress.finish();
        traceLoad.finish();
        return completed;
    }

    void Raytracer::setUpCausticNets(Frame& frame)
    {
        if (causticNets)
        {
            // (the release of a large window's patches of waves takes up to half a second)
            frame.progress.beginPass(RenderProgress::Pass::WaterNets, Zero<ASizeT>());
        }
        causticNets = CausticNets::of(*running.sceneShader, std::move(causticNets));
        for (auto& context : frame.spectralContexts)
        {
            context.causticNets = causticNets.get();
        }
    }

    // The caustics by photons (traceCaustics), of the first round's contexts: the further rounds' have wavelengths
    // between theirs. Kept like the irradiance records, which hold their light too
    void Raytracer::traceCaustics(Frame& frame)
    {
        if (running.causticPhotons == Zero<ASizeT>() || running.maxTraceDepth == Zero<ASizeT>()
            || !isDistributed(running))
        {
            caustics.reset();
            // (kept contexts still point to the last map)
            for (auto& context : frame.spectralContexts)
            {
                context.caustics = nullptr;
            }
            return;
        }
        if (!keepsCaustics || !caustics || causticPhotons != running.causticPhotons)
        {
            frame.progress.beginPass(RenderProgress::Pass::CausticPhotons, One<ASizeT>());
            const auto load = PassLoad("caustics", running.logPassLoad);
            const auto contexts = std::span<const SpectralContext>(frame.spectralContexts)
                                      .first(static_cast<ASizeT>(frame.subSamplesCount) * frame.perSubSample);
            const auto [eye, pixelAngle] = frame.view();
            caustics = raytracer::traceCaustics(
                running, contexts, eye, pixelAngle, [&frame] { return frame.causticsCancelled(); }, running.statistics
            );
            causticPhotons = running.causticPhotons;
            load.finish();
            if (frame.causticsCancelled())
            {
                // not all of the photons, or not the newer request's: the next render sends them anew
                caustics.reset();
                for (auto& context : frame.spectralContexts)
                {
                    context.caustics = nullptr;
                }
                return;
            }
            causticsOutdated = false;
            if (caustics)
            {
                Log.info([sent = running.causticPhotons, landed = caustics->size()]
                {
                    return "Caustics: " + std::to_string(landed) + " photons landed of " + std::to_string(sent);
                });
            }
        }
        for (auto& context : frame.spectralContexts)
        {
            context.caustics = caustics.get();
        }
    }

    // Irradiance caching: the records of each sub-sample of the first round (a set of its contexts), on grids from
    // coarse to fine, at the pixels where the coarser grids' records don't cover the hit yet. A level's rays see
    // only the records of the coarser levels, so that the records don't depend on the threads' order. A record
    // takes one of its sub-sample's contexts by a hash of its pixel (the pixels' turns would give a grid's pixels
    // the same few), so that its neighbours have the irradiance at other wavelengths.
    void Raytracer::traceIrradianceRecords(Frame& frame)
    {
        // the photons are this scene's already, and so are the records from here on, also where the render is cancelled
        // between two of their levels
        recordsOutdated = false;
        if (!running.irradianceCaching || running.diffuseSamples == Zero<ASizeT>())
        {
            irradianceRecords.reset();
            return;
        }
        const auto& rays = frame.rays;
        const auto& spectralContexts = frame.spectralContexts;
        const auto subSamplesCount = frame.subSamplesCount;
        const auto perSubSample = frame.perSubSample;
        const auto& sceneResolution = running.image->getResolution();

        // the records of the render before, where only the camera moved since (keepIrradianceRecords): they are
        // the scene's, not the view's, and this frame's contexts have the wavelengths of theirs. The levels below
        // then trace records only where the new view isn't covered. Not without end: a camera that travels far
        // leaves records behind it
        // a sub-sample's pixel contexts whose tents hold lines keep their records' irradiance apart: shifted to the
        // other contexts' wavelengths, a record's lines would smear over 50 nm and light the hits in blotches
        const auto withLines = concentratesLines(spectralContexts);
        const auto separateContexts = perSubSample > One<ASizeT>() && withLines;
        // the further rounds of adaptive sampling take the first round's records at their own wavelengths, but for
        // those lines: they trace their diffuse rays then
        const auto laterContexts =
            withLines ? Zero<ASizeT>() : spectralContexts.size() - subSamplesCount * perSubSample;
        const auto kept = keepsRecords && irradianceRecords
            && irradianceRecords->fits(subSamplesCount * perSubSample, perSubSample, separateContexts)
            && irradianceRecords->size() <= MaxKeptRecords;
        if (kept)
        {
            irradianceRecords->setContexts(spectralContexts.data(), laterContexts);
        }
        else
        {
            irradianceRecords = std::make_unique<IrradianceCache>(
                spectralContexts.data(), subSamplesCount * perSubSample, perSubSample, IrradianceAccuracy,
                separateContexts
            );
            irradianceRecords->setContexts(spectralContexts.data(), laterContexts);
        }
        frame.irradianceCache = irradianceRecords.get();
        const auto keptRecords = irradianceRecords->size();
        const auto width = static_cast<int>(x(sceneResolution));
        const auto height = static_cast<int>(y(sceneResolution));
        const auto cullingMask = frame.viewMedium.cullingMask(running.cullingOrientation);
        // for the radii in pixels
        const auto pixelAngle = frame.view().pixelAngle;
        const auto sets = static_cast<ASizeT>(subSamplesCount);
        // the pixels of a level's grid that the coarser grids don't have
        const auto pixelsOfLevel = [width, height](const int grid)
        {
            auto pixels = std::vector<Size2>();
            for (auto py = 0; py < height; py += grid)
            {
                for (auto px = 0; px < width; px += grid)
                {
                    if (grid == CoarsestRecordGrid || px % (2 * grid) != 0 || py % (2 * grid) != 0)
                    {
                        pixels.emplace_back(static_cast<ASizeT>(px), static_cast<ASizeT>(py));
                    }
                }
            }
            return pixels;
        };
        auto candidates = Zero<ASizeT>();
        for (auto grid = CoarsestRecordGrid; grid >= FinestRecordGrid; grid /= 2)
        {
            candidates += pixelsOfLevel(grid).size() * sets;
        }
        frame.progress.beginPass(RenderProgress::Pass::IrradianceRecords, candidates);
        for (auto grid = CoarsestRecordGrid; grid >= FinestRecordGrid; grid /= 2)
        {
            const auto pixels = pixelsOfLevel(grid);
            auto slots = std::vector<IrradianceRecord, AlignedAllocator<IrradianceRecord>>(pixels.size() * sets);
            // each slot's irradiance at its set's contexts, where they are kept apart
            auto slotIrradiances =
                IrradianceCache::SpectrumList(separateContexts ? slots.size() * perSubSample : Zero<ASizeT>());
            auto origins = std::vector<Float4, AlignedAllocator<Float4>>(slots.size());
            const auto recordsChunk =
                std::clamp(static_cast<int>(slots.size()) / LeastRecordChunks, 1, MostRecordsPerChunk);
            const auto levelName = "records " + std::to_string(grid);
            auto levelLoad = PassLoad(levelName.c_str(), running.logPassLoad);
#pragma omp parallel
            {
                auto cache = RaytracerCache(running);
                cache.irradianceCache = frame.irradianceCache;
                StatisticsCookie::current = &cache.statistics;
                RayMedia viewMedia;
                // chunks of records, each to the next free thread and with a fresh shadow cache, as the tiles
#pragma omp for schedule(dynamic, recordsChunk) nowait
                for (int i = 0; i < static_cast<int>(slots.size()); ++i)
                {
                    const auto slot = static_cast<ASizeT>(i);
                    if (frame.cancelled())
                    {
                        continue;
                    }
                    if (i % recordsChunk == 0)
                    {
                        cache.resetShadowCache();
                    }
                    const auto s = slot % sets;
                    const auto& pixel = pixels[slot / sets];
                    const auto imageIndex = PixelRays::imageIndexOfPixel(pixel, sceneResolution);
                    const auto context = s * perSubSample
                        + deriveSeed(static_cast<UInt_32>(imageIndex), RecordContextSeed) % perSubSample;
                    const auto pixelXYf = convert<Float4>(pixel);
                    const auto ray = rays.setupRayOfSampleInPixel(
                        s, rays.pixelNearTopLeft(pixelXYf), rays.pixelFarTopLeft(pixelXYf)
                    );
                    auto raytrace = Raytrace(
                        RayCast(ray, cullingMask, Zero<Size2>(), running.maxDistance), nullptr, Zero<ASizeT>(),
                        One<Float>(), &spectralContexts[context], primarySeed(imageIndex, s, running.seedOffset)
                    );
                    raytrace.strataSeed = primarySeed(imageIndex, Zero<ASizeT>(), running.seedOffset);
                    raytrace.stratum = static_cast<UInt_32>(s);
                    frame.viewMedium.enter(raytrace, viewMedia);
                    raytrace.cone = rays.coneOf(ray);
                    cache.recording = &slots[slot];
                    cache.recordingContexts = separateContexts ? &slotIrradiances[slot * perSubSample] : nullptr;
                    // for the record: the pixel's light isn't needed
                    (void)trace(raytrace, cache);
                    cache.recording = nullptr;
                    cache.recordingContexts = nullptr;
                    origins[slot] = ray.origin;
                    frame.progress.advance(One<ASizeT>());
                }
                levelLoad.threadDone();
#pragma omp barrier
#pragma omp critical
                {
                    running.statistics.merge(cache.statistics);
                }
                StatisticsCookie::current = nullptr;
            }
            levelLoad.finish();
            if (frame.cancelled())
            {
                return;
            }

            // the validity radii from MinRecordPixels to twice the grid, in pixels at the record's distance, apart
            // from the radius: they bound the record's validity, but not its neighbours' (by the cap they would
            // shrink after the finer levels' candidates took them as covering; the least radius would make a gap of a
            // centimetre a feature of 15 pixels)
            auto levelRecords = std::vector<std::vector<IrradianceRecord>>(sets);
            auto levelIrradiances =
                std::vector<IrradianceCache::SpectrumList>(separateContexts ? sets : Zero<ASizeT>());
            for (auto slot = Zero<ASizeT>(); slot < slots.size(); ++slot)
            {
                auto record = slots[slot];
                if (!(record.radius > Zero<Float>()))
                {
                    continue;
                }
                const auto pixelSize = length3(record.position - origins[slot]) * pixelAngle / IrradianceAccuracy;
                record.minRadius = MinRecordPixels * pixelSize;
                record.maxRadius = static_cast<Float>(2 * grid) * pixelSize;
                levelRecords[slot % sets].push_back(record);
                if (separateContexts)
                {
                    const auto from = slotIrradiances.begin() + static_cast<std::ptrdiff_t>(slot * perSubSample);
                    levelIrradiances[slot % sets].insert(
                        levelIrradiances[slot % sets].end(), from, from + static_cast<std::ptrdiff_t>(perSubSample)
                    );
                }
            }
            frame.irradianceCache->addLevel(levelRecords, kept, separateContexts ? &levelIrradiances : nullptr);
        }
        Log.info([records = frame.irradianceCache->size(), keptRecords]
        {
            return "Irradiance cache: " + std::to_string(records) + " records"
                + (keptRecords > Zero<ASizeT>() ? ", " + std::to_string(keptRecords) + " kept" : std::string());
        });
    }

    // Adaptive sampling: every pixel takes its first round of sub-samples, then the further rounds its neighbours'
    // spread asks for (AdaptiveRounds), each round on the grid shifted within the sub-samples' cells (Roberts' R2
    // sequence) and at its own hero wavelengths. Its sub-samples continue the pixel's sample sequence
    // (Raytrace::stratum). Both passes go over the image's tiles, every tile's first round before any further one.
    void Raytracer::tracePixels(Frame& frame)
    {
        const auto tilesCount = static_cast<ASizeT>(frame.tiles.count());
        if (frame.rays.throughLens && frame.denoising)
        {
            const auto resolution = frame.guides.getResolution();
            lensBlurs.resize(x(resolution) * y(resolution));
            frame.lensBlurs = &lensBlurs;
        }
        frame.progress.beginPass(RenderProgress::Pass::FirstRound, tilesCount);
        auto firstRoundLoad = PassLoad("first round", running.logPassLoad);
        auto adaptiveLoad = PassLoad("adaptive rounds", running.logPassLoad);
#pragma omp parallel
        {
            // per worker states
            auto cache = RaytracerCache(running);
            cache.irradianceCache = frame.irradianceCache;
            cache.albedoContext = running.sensor ? &frame.spectralContexts.front() : nullptr;
            StatisticsCookie::current = &cache.statistics;

            const auto cancelled = [&frame] { return frame.cancelled(); };
            forEachTile(
                frame.tiles, cache, frame.progress, cancelled,
                [this, &frame, &cache](const Size2& tileStart, const Size2& tileExtent)
                {
                    traceFirstRound(frame, tileStart, tileExtent, cache);
                    frame.showTile(*running.image, tileStart, tileExtent);
                    return true;
                }
            );
            firstRoundLoad.threadDone();
#pragma omp barrier
#pragma omp single
            {
                firstRoundLoad.finish();
                if (frame.adaptiveRounds > Zero<ASizeT>())
                {
                    frame.progress.beginPass(RenderProgress::Pass::FurtherRounds, tilesCount);
                }
                adaptiveLoad.start();
            }

            // the further rounds, where the pixels' neighbours spread
            if (frame.adaptiveRounds > Zero<ASizeT>())
            {
                forEachTile(
                    frame.tiles, cache, frame.progress, cancelled,
                    [this, &frame, &cache](const Size2& tileStart, const Size2& tileExtent)
                    {
                        const auto refined = traceFurtherRounds(frame, tileStart, tileExtent, cache);
                        if (refined)
                        {
                            frame.showTile(*running.image, tileStart, tileExtent);
                        }
                        return refined;
                    }
                );
            }
            adaptiveLoad.threadDone();

#pragma omp critical
            {
                // merge per worker statistics to one global statistic
                running.statistics.merge(cache.statistics);
            }
            StatisticsCookie::current = nullptr;
        }
        if (frame.adaptiveRounds > Zero<ASizeT>())
        {
            adaptiveLoad.finish();
        }
    }

    namespace
    {
        // What the pinhole sees through the middle of a pixel whose rays go through a lens: how far its hit is, and
        // the hit's object in the pass index map (0: none). Outlines and picking stay the pinhole's, where every
        // object has one place
        [[nodiscard]] Float pinholeHit(const SceneShader& sceneShader, const RayCast& rayCast, UInt_32& passIndex)
        {
            SceneIntersection intersection;
            const auto distance = sceneShader.findNearestIntersection(rayCast, nullptr, intersection);
            if (outOfReach(rayCast, distance))
            {
                return rayCast.maxDistance;
            }
            // every object that is shaded is an ObjectShader (Raytracer::traceSurface)
            assert(dynamic_cast<const ObjectShader*>(intersection.object));
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            passIndex = static_cast<const ObjectShader*>(intersection.object)->getPassIndex();
            return distance;
        }
    }

    // The first round of a tile's pixels: each pixel's primary rays are generated where they are traced
    void Raytracer::traceFirstRound(
        Frame& frame, const Size2& tileStart, const Size2& tileExtent, RaytracerCache& cache
    )
    {
        const auto& configuration = cache.configuration;
        const auto& rays = frame.rays;
        const auto subSamplesCount = frame.subSamplesCount;
        const auto perSubSample = frame.perSubSample;
        const auto cullingMask = frame.viewMedium.cullingMask(configuration.cullingOrientation);
        RayMedia viewMedia;
        const auto& resolution = configuration.image->getResolution();
        const auto throughLens = rays.throughLens;
        // the further rays of a blurred pixel count after those of the adaptive rounds (their seeds, strata and points
        // of the lens)
        const auto laterRays = subSamplesCount * static_cast<Size2::ValueType>(frame.adaptiveRounds);
        cache.statistics.primaryRays += x(tileExtent) * y(tileExtent) * subSamplesCount;

        // the luminances of a tile row's sub-samples, a pixel's in blocks of 8 lanes, for the paired errors (a tile
        // too narrow for a partner of every pixel takes the spread of each pixel's own sub-samples)
        const auto columns = static_cast<ASizeT>(x(tileExtent));
        const auto paired = frame.pairedErrors && columns >= Two<ASizeT>() * PairedColumns;
        const auto blocks = (static_cast<ASizeT>(subSamplesCount) + 7) / 8;
        auto rowLuminances = std::vector<Float8, AlignedAllocator<Float8>>(paired ? columns * blocks : Zero<ASizeT>());
        // a sub-sample's share of its pixel's spectra, as of its colour (PixelRays::samplePixel)
        const auto spectralShare = Float8(rays.ssAvg, rays.ssAvg);

        for (auto row = Zero<Size2::ValueType>(); row < y(tileExtent); ++row)
        {
            std::ranges::fill(rowLuminances, Zero<Float8>());
            for (auto column = Zero<Size2::ValueType>(); column < x(tileExtent); ++column)
            {
                const auto pixel = tileStart + Size2(column, row);
                const auto pixelXYf = convert<Float4>(pixel);
                const auto nearTL = rays.pixelNearTopLeft(pixelXYf);
                const auto farTL = rays.pixelFarTopLeft(pixelXYf);
                const auto imageIndex = PixelRays::imageIndexOfPixel(pixel, resolution);
                const auto outputPixel = configuration.image->getData() + imageIndex;
                // the pixel's sums start at 0 here, where they are written next: the buffers are those of a render
                // before (takeOutputBuffers, frameImage), and a pass of zeros over all of them took 0.5 ms of a
                // preview's frame
                store(Zero<Float4>(), outputPixel);
                (*configuration.passIndexMap)[imageIndex] = Zero<UInt_32>();
                if (frame.spectralImage)
                {
                    (*frame.spectralImage)[imageIndex] = Zero<Float8>();
                }
                if (frame.denoising)
                {
                    frame.guides[imageIndex] = Zero<Float4>();
                    frame.albedos[imageIndex] = Zero<Float4>();
                }
                if (frame.fogImage)
                {
                    frame.fogImage->clear(imageIndex);
                }
                if (frame.subSampleMoments)
                {
                    frame.moments[imageIndex] = Zero<Float4>();
                }
                const auto context = pixelContext(pixel, perSubSample);
                // the sub-samples of a pixel continue one sample sequence, the one of its first sub-sample
                const auto strataSeed = primarySeed(imageIndex, Zero<ASizeT>(), configuration.seedOffset);
                const auto pixelDepthMask = x_yzw(Infinity<Float4>(), NegativeInfinity<Float4>());
                auto lensOrder = PixelRays::LensOrder();
                auto raysOfPixel = subSamplesCount;
                if (throughLens)
                {
                    // the pass index and the depth are the pinhole's
                    lensOrder = rays.lensOrderOf(strataSeed);
                    const auto pinhole = RayCast(
                        rays.setupRayOfPixel(nearTL, farTL), cullingMask, Zero<Size2>(), configuration.maxDistance
                    );
                    cache.statistics.primaryRays += One<ASizeT>();
                    const auto distance = pinholeHit(
                        *configuration.sceneShader, pinhole, (*configuration.passIndexMap)[imageIndex]
                    );
                    store(
                        rays.superSampledPixelDepth(PixelRays::samplePixelDepth(pixelDepthMask, Float4(distance))),
                        configuration.depthMap->getData() + imageIndex
                    );
                    raysOfPixel = primaryRaysOfBlur(
                        rays.blurDiameter(rays.viewDepth(pinhole.ray, distance)), configuration.dofPrimaryRays,
                        subSamplesCount
                    );
                }

                auto spread = SubSampleSpread();
                // through a lens, a pixel's primary rays: as many as the most blurred of what they see asks for (a
                // sharp pixel beside a blurred edge), in rounds over its sub-samples
                auto blurredRays = raysOfPixel;
                auto widestBlur = Zero<Float>();
                // Timing for each pixel: its last sub-sample's
                auto start = Zero<Int_64>();
                for (auto s = Zero<Size2::ValueType>(); s < raysOfPixel; ++s)
                {
                    // Read start-time
                    start = perPixelTiming();

                    // interpolate the camera-point's top-left on the view-plane (a blurred pixel's further rounds
                    // see its sub-samples again, at their wavelengths, through other points of the lens)
                    const auto gridSample = s % subSamplesCount;
                    const auto sample = s < subSamplesCount ? s : s + laterRays;
                    const auto pinholeRay = rays.setupRayOfSampleInPixel(gridSample, nearTL, farTL);
                    const auto rayCast = RayCast(
                        throughLens ? rays.rayThroughLens(pinholeRay, lensOrder, sample) : pinholeRay, cullingMask,
                        Zero<Size2>(), configuration.maxDistance
                    );
                    auto raytrace = Raytrace(
                        rayCast, nullptr, Zero<ASizeT>(), One<Float>(),
                        &frame.spectralContexts[gridSample * perSubSample + context],
                        primarySeed(imageIndex, sample, configuration.seedOffset)
                    );
                    frame.viewMedium.enter(raytrace, viewMedia);
                    raytrace.strataSeed = strataSeed;
                    raytrace.stratum = static_cast<UInt_32>(sample);
                    raytrace.cone = throughLens ? rays.lensConeOf(rayCast.ray) : rays.coneOf(rayCast.ray);
                    takeWidth(raytrace);
                    if (raysOfPixel > subSamplesCount)
                    {
                        // a blurred pixel's primary rays share the pixel: each hit's budget of shadow, glossy and
                        // diffuse rays is its share of the sub-samples', not a whole sub-sample's, with which 8
                        // primary rays took a preview 7 times the pinhole's time (the Portrait scene's first round:
                        // 25 s for 3.7)
                        raytrace.visibilityIndex = static_cast<Float>(subSamplesCount)
                            / static_cast<Float>(raysOfPixel);
                    }

                    auto features = PixelFeatures();
                    if (frame.denoising)
                    {
                        raytrace.features = &features;
                    }
                    auto fog = PrimaryFog();
                    if (frame.fogImage)
                    {
                        fog = Frame::primaryFog(pixel);
                        raytrace.fog = &fog;
                    }
                    if (raytrace.stratum == frame.passIndexSubSample && !throughLens)
                    {
                        raytrace.passIndex = &(*configuration.passIndexMap)[imageIndex];
                    }
                    const auto hit = trace(raytrace, cache);
                    if (throughLens)
                    {
                        const auto blur = rays.blurDiameter(rays.viewDepth(rayCast.ray, x(hit.depth)));
                        // (one that is no number counts as none)
                        widestBlur = blur > widestBlur ? blur : widestBlur;
                        blurredRays = max(
                            blurredRays, primaryRaysOfBlur(blur, configuration.dofPrimaryRays, subSamplesCount)
                        );
                        raysOfPixel = blurredRays;
                    }
                    const auto& contextOfRay = *raytrace.spectralContext;
                    const auto light = primaryLight(frame.seen(hit, contextOfRay), contextOfRay);
                    if (frame.fogImage)
                    {
                        frame.addFog(imageIndex, fog, *raytrace.spectralContext);
                    }
                    cache.statistics.missedPrimaryRays += static_cast<ASizeT>(outOfReach(rayCast, x(hit.depth)));

                    const auto displayRGB = raytrace.spectralContext->signal.displayOf(light);
                    // Sample colour into output
                    rays.samplePixel(outputPixel, displayRGB.value);
                    if (frame.spectralImage)
                    {
                        auto& spectra = (*frame.spectralImage)[imageIndex];
                        spectra = multiplyAdd(light.data, spectralShare, spectra);
                    }

                    // Fill depth information and store it in depthMap
                    if (!throughLens)
                    {
                        const auto depth =
                            rays.superSampledPixelDepth(PixelRays::samplePixelDepth(pixelDepthMask, hit.depth));
                        store(depth, configuration.depthMap->getData() + imageIndex);
                    }

                    if (frame.subSampleMoments)
                    {
                        frame.addMoments(imageIndex, displayRGB.value);
                    }
                    if (frame.denoising && features.depth > Zero<Float>())
                    {
                        frame.guides[imageIndex] += blend<false, false, false, true>(
                            features.normal, Float4(features.depth)
                        );
                        frame.albedos[imageIndex] += blend<false, false, false, true>(
                            features.albedo, One<Float4>()
                        );
                    }
                    if (paired)
                    {
                        // (the first round over the sub-samples: the partner's are at the same wavelengths)
                        if (s < subSamplesCount)
                        {
                            rowLuminances[column * blocks + s / 8][static_cast<ASizeT>(s % 8)] =
                                SubSampleSpread::luminanceOf(displayRGB.value);
                        }
                    }
                    else if (frame.adaptiveRounds > Zero<ASizeT>())
                    {
                        spread.add(displayRGB.value);
                    }
                }
                if (frame.lensBlurs)
                {
                    (*frame.lensBlurs)[imageIndex] = widestBlur;
                }
                if (raysOfPixel != subSamplesCount)
                {
                    // the mean of a blurred pixel's primary rays (each was added as a sub-sample's share)
                    cache.statistics.primaryRays += raysOfPixel - subSamplesCount;
                    const auto share = static_cast<Float>(subSamplesCount) / static_cast<Float>(raysOfPixel);
                    store(Float4(outputPixel) * Float4(share), outputPixel);
                    if (frame.spectralImage)
                    {
                        (*frame.spectralImage)[imageIndex] *= Float8(share);
                    }
                }
                if (frame.fogImage)
                {
                    // the image has the fog's light while the tiles show (RenderProgress), until the denoiser takes it
                    // out again (Raytracer::denoise)
                    store(Float4(outputPixel) + frame.fogImage->meanOf(imageIndex), outputPixel);
                }
                // Store timings: one logarithm per pixel
                store(perPixelTiming(start), configuration.timingMap->getData() + imageIndex);
                if (!paired && frame.adaptiveRounds > Zero<ASizeT>())
                {
                    frame.adaptive.setFirstRoundError(imageIndex, spread.error());
                }
            }
            if (paired)
            {
                for (auto column = Zero<ASizeT>(); column < columns; ++column)
                {
                    const auto partner = column >= PairedColumns ? column - PairedColumns : column + PairedColumns;
                    frame.adaptive.setFirstRoundError(
                        PixelRays::imageIndexOfPixel(
                            tileStart + Size2(static_cast<Size2::ValueType>(column), row), resolution
                        ),
                        SubSampleSpread::pairedError(
                            &rowLuminances[column * blocks], &rowLuminances[partner * blocks], blocks, subSamplesCount
                        )
                    );
                }
            }
        }
    }

    // The further rounds of a tile's pixels, where their neighbours' first round spreads; whether any pixel took one
    bool Raytracer::traceFurtherRounds(
        Frame& frame, const Size2& tileStart, const Size2& tileExtent, RaytracerCache& cache
    )
    {
        const auto& configuration = cache.configuration;
        auto refined = false;
        for (auto row = Zero<Size2::ValueType>(); row < y(tileExtent); ++row)
        {
            for (auto column = Zero<Size2::ValueType>(); column < x(tileExtent); ++column)
            {
                const auto pixel = tileStart + Size2(column, row);
                const auto rounds =
                    frame.adaptive.roundsOf(pixel, frame.adaptiveRounds, configuration.adaptiveThreshold);
                if (rounds == Zero<ASizeT>())
                {
                    continue;
                }
                const auto imageIndex = PixelRays::imageIndexOfPixel(pixel, configuration.image->getResolution());
                const auto start = perPixelTiming();
                refinePixel(frame, pixel, rounds, cache);
                refined = true;

                // the timing of the pixel's last sub-sample and of its further rounds (log(ticks + 1) each)
                const auto timing = configuration.timingMap->getData() + imageIndex;
                const auto ticks = vectorization::exp(Float4(timing)) + vectorization::exp(perPixelTiming(start));
                store(vectorization::log(ticks - One<Float4>()), timing);
            }
        }
        return refined;
    }

    // A pixel's further rounds of sub-samples: its mean over the first round and these
    void Raytracer::refinePixel(Frame& frame, const Size2& pixel, const ASizeT rounds, RaytracerCache& cache)
    {
        const auto& configuration = cache.configuration;
        const auto& rays = frame.rays;
        const auto subSamplesCount = frame.subSamplesCount;
        const auto perSubSample = frame.perSubSample;
        const auto imageIndex = PixelRays::imageIndexOfPixel(pixel, configuration.image->getResolution());
        const auto outputPixel = configuration.image->getData() + imageIndex;
        const auto pixelXYf = convert<Float4>(pixel);
        const auto nearTL = rays.pixelNearTopLeft(pixelXYf);
        const auto farTL = rays.pixelFarTopLeft(pixelXYf);
        const auto cullingMask = frame.viewMedium.cullingMask(configuration.cullingOrientation);
        RayMedia viewMedia;
        const auto strataSeed = primarySeed(imageIndex, Zero<ASizeT>(), configuration.seedOffset);
        const auto context = pixelContext(pixel, perSubSample);
        const auto throughLens = rays.throughLens;
        const auto lensOrder = throughLens ? rays.lensOrderOf(strataSeed) : PixelRays::LensOrder();

        // the pixel holds the mean of the first round, and in denoised frames the fog's light besides
        const auto firstRound =
            Float4(outputPixel) - (frame.fogImage ? frame.fogImage->meanOf(imageIndex) : Zero<Float4>());
        auto sum = Zero<Float4>();
        auto spectralSum = Zero<Float8>();
        for (auto round = One<ASizeT>(); round <= rounds; ++round)
        {
            const auto shift = sequencePoint2D(Zero<UInt4_32>(), round)
                - Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>());
            const auto shiftX = xxxx(shift);
            const auto shiftY = yyyy(shift);
            const auto shiftedNearTL = nearTL + rays.ssNearRightDir * shiftX + rays.ssNearBottomDir * shiftY;
            const auto shiftedFarTL = farTL + rays.ssFarRightDir * shiftX + rays.ssFarBottomDir * shiftY;
            for (auto s = Zero<Size2::ValueType>(); s < subSamplesCount; ++s)
            {
                const auto subSample = round * subSamplesCount + s;
                const auto pinholeRay = rays.setupRayOfSampleInPixel(s, shiftedNearTL, shiftedFarTL);
                const auto rayCast = RayCast(
                    throughLens ? rays.rayThroughLens(pinholeRay, lensOrder, subSample) : pinholeRay, cullingMask,
                    Zero<Size2>(), configuration.maxDistance
                );
                auto raytrace = Raytrace(
                    rayCast, nullptr, Zero<ASizeT>(), One<Float>(),
                    &frame.spectralContexts[subSample * perSubSample + context],
                    primarySeed(imageIndex, subSample, configuration.seedOffset)
                );
                frame.viewMedium.enter(raytrace, viewMedia);
                raytrace.strataSeed = strataSeed;
                raytrace.stratum = static_cast<UInt_32>(subSample);
                raytrace.cone = throughLens ? rays.lensConeOf(rayCast.ray) : rays.coneOf(rayCast.ray);
                takeWidth(raytrace);
                auto fog = PrimaryFog();
                if (frame.fogImage)
                {
                    fog = Frame::primaryFog(pixel);
                    raytrace.fog = &fog;
                }

                const auto hit = trace(raytrace, cache);
                const auto& contextOfRay = *raytrace.spectralContext;
                const auto light = primaryLight(frame.seen(hit, contextOfRay), contextOfRay);
                if (frame.fogImage)
                {
                    frame.addFog(imageIndex, fog, *raytrace.spectralContext);
                }
                cache.statistics.primaryRays += One<ASizeT>();
                cache.statistics.missedPrimaryRays += static_cast<ASizeT>(outOfReach(rayCast, x(hit.depth)));
                const auto displayRGB = raytrace.spectralContext->signal.displayOf(light);
                sum += displayRGB.value;
                if (frame.spectralImage)
                {
                    spectralSum += light.data;
                }
                if (frame.subSampleMoments)
                {
                    frame.addMoments(imageIndex, displayRGB.value);
                }
            }
        }
        const auto mean = (firstRound + sum * rays.ssAvg) / Float4(static_cast<Float>(rounds + One<ASizeT>()));
        store(frame.fogImage ? mean + frame.fogImage->meanOf(imageIndex) : mean, outputPixel);
        if (frame.spectralImage)
        {
            auto& spectra = (*frame.spectralImage)[imageIndex];
            spectra = (spectra + spectralSum * Float8(rays.ssAvg, rays.ssAvg))
                / Float8(static_cast<Float>(rounds + One<ASizeT>()));
        }
    }

    // Denoises the image by the guides the first round left (RaytraceBaseParameters::denoise)
    void Raytracer::denoise(Frame& frame)
    {
        if (!frame.denoising)
        {
            return;
        }
        frame.progress.beginPass(RenderProgress::Pass::Denoising, Zero<ASizeT>());
        const auto denoisingLoad = PassLoad("denoising", running.logPassLoad);
        auto& guides = frame.guides;
        auto& albedos = frame.albedos;
        // where a lens blurs, the guides of what the blur shows
        if (frame.lensBlurs)
        {
            smoothBlurredGuides(guides, albedos, *frame.lensBlurs);
        }
        // the guides' means over the hits; pixels without any keep depth 0
        const auto count = static_cast<int>(x(guides.getResolution()) * y(guides.getResolution()));
#pragma omp parallel for
        for (int i = 0; i < count; ++i)
        {
            const auto index = static_cast<ASizeT>(i);
            ATrousDenoiser::meanGuides(guides[index], albedos[index]);
            if (frame.fogImage)
            {
                // the surfaces' light alone (traceFirstRound)
                (*running.image)[index] -= frame.fogImage->meanOf(index);
            }
        }
        // the buffers of the frame before; a large image's are released with the frame
        const auto pixels = static_cast<ASizeT>(count);
        ATrousDenoiser(guides, albedos, pixels <= MaxRecycledPixels ? denoiserWorkspace : nullptr)
            .denoise(
                *running.image, frame.subSampleMoments ? &frame.moments : nullptr, frame.lineContexts,
                frame.spectralImage
            );
        if (frame.fogImage)
        {
            frame.fogImage->addFiltered(*running.image, frame.spectralImage);
        }
        denoisingLoad.finish();
    }

    void Raytracer::diffract(Frame& frame)
    {
        const auto& lens = running.lens;
        // (a sensor's image without its spectra has no wavelengths to spread by)
        if (!lens.isOpen() || !lens.diffracts || (running.sensor && !frame.spectralImage))
        {
            return;
        }
        const auto diffractionLoad = PassLoad("diffraction", running.logPassLoad);
        const auto columns = static_cast<ASizeT>(x(running.image->getResolution()));
        const auto phase = lens.pixelPhase(PixelRays::sensorDistance(running.view, lens.sensorWidth), columns);
        const auto result =
            diffractImage(*running.image, frame.spectralImage, shading::ApertureShape(lens.blades), phase);
        diffractionLoad.finish();
        Log.info([result]
        {
            return "Diffraction: " + std::to_string(result.sources) + " pixels' light over "
                + std::to_string(result.reach) + " pixels";
        });
    }

    // The light along a ray and how far it goes: that of the surface it hits, or of the background
    IlluminatedIntersection Raytracer::trace(const Raytrace& raytrace, RaytracerCache& cache)
    {
        // a branch: most rays have no width and end at their nearest hit
        const auto wide = hasWidth(raytrace.rayCast);
        auto hit = wide ? traceThroughCutouts(raytrace, cache) : traceSurface(raytrace, cache, nullptr);
        if (wide)
        {
            return hit;
        }
        // (the background has its air and its clouds)
        const auto distance = x(hit.depth);
        if (!outOfReach(raytrace.rayCast, distance) && airMayShow(raytrace, distance, cache))
        {
            passThroughAir(raytrace, distance, hit.color, raytrace.features, cache);
        }
        if (cache.configuration.sceneShader->getFog())
        {
            passThroughFog(raytrace, hit, cache);
        }
        return hit;
    }

    bool Raytracer::airMayShow(const Raytrace& raytrace, const Float distance, const RaytracerCache& cache) noexcept
    {
        return !(cache.recording && raytrace.traceDepth == Zero<ASizeT>())
            && cache.configuration.sceneShader->airShows(
                raytrace.rayCast.ray, distance, *raytrace.spectralContext
            )
            && !frontfaceCulled(raytrace.rayCast);
    }

    ARCH_NOINLINE AirVeil
    Raytracer::airAlong(const Raytrace& raytrace, const Float distance, RaytracerCache& cache)
    {
        const auto& sceneShader = *cache.configuration.sceneShader;
        const auto& ray = raytrace.rayCast.ray;
        const auto& context = *raytrace.spectralContext;
        const auto inClouds = sceneShader.mayMeetClouds(ray.origin, ray.origin + ray.direction * Float4(distance));
        if (!inClouds && distance < OpenAir * sceneShader.getHeatSurroundings().unitsPerMeter)
        {
            const auto start = sceneShader.withoutRoom(ray, distance);
            const auto place = start + (distance - start)
                * x(sequencePoint2D(deriveSeed(raytrace.seed, AirSeed), Zero<ASizeT>()));
            const auto up = RayCast(
                Ray(ray.origin + ray.direction * Float4(place), OneY<Float4>()), cullingOrientationToMask(Zero<Int>()),
                Zero<Size2>(), std::numeric_limits<Float>::max()
            );
            SceneIntersection roof;
            cache.statistics.shadowRays += One<ASizeT>();
            if (!outOfReach(up, sceneShader.findAnyIntersection(up, nullptr, roof)))
            {
                return {};
            }
            cache.statistics.missedShadowRays += One<ASizeT>();
        }
        return sceneShader.veilOfAir(ray, distance, context, vectorization::abs(raytrace.cone.angle()));
    }

    void Raytracer::passThroughAir(
        const Raytrace& raytrace, const Float distance, spectral::Spectrum& color, PixelFeatures* const features,
        RaytracerCache& cache
    )
    {
        const auto veil = airAlong(raytrace, distance, cache);
        if (!(veil.passed < One<Float>()))
        {
            return;
        }
        color = color * veil.transmittance + veil.light;
        const auto& ray = raytrace.rayCast.ray;
        if (features && !raytrace.spectralContext->heat
            && cache.configuration.sceneShader->mayMeetClouds(
                ray.origin, ray.origin + ray.direction * Float4(distance)
            ))
        {
            // the clouds' shapes have no noise: the denoiser keeps them as it keeps a texture's
            const auto shown = raytrace.spectralContext->signal.displayOf(veil.light).value;
            features->albedo = features->albedo * Float4(veil.passed)
                + zeroW(vectorization::sqrt(min(max(shown, Zero<Float4>()), One<Float4>())));
        }
    }

    ARCH_NOINLINE void
    Raytracer::passThroughFog(const Raytrace& raytrace, IlluminatedIntersection& hit, RaytracerCache& cache)
    {
        const auto fog = fogAlong(raytrace, hit, raytrace, Zero<Float>(), cache);
        hit.color = hit.color * fog.transmittance;
        addFogLight(raytrace, fog, One<Float>(), hit.color);
    }

    void Raytracer::addFogLight(
        const Raytrace& raytrace, const FogScattering& fog, const Float share, spectral::Spectrum& color
    ) noexcept
    {
        color += fog.before * share;
        if (raytrace.fog)
        {
            raytrace.fog->light += fog.light * share;
            raytrace.fog->expected += fog.expected * share;
            // (the nearest hit's of a ray that goes on behind cutouts)
            raytrace.fog->depth = raytrace.fog->depth > Zero<Float>() ? raytrace.fog->depth : fog.depth;
            return;
        }
        color += fog.light * share;
    }

    FogScattering Raytracer::fogAlong(
        const Raytrace& raytrace, const IlluminatedIntersection& hit, const Raytrace& whole, const Float travelled,
        RaytracerCache& cache
    )
    {
        const auto& configuration = cache.configuration;
        if (frontfaceCulled(raytrace.rayCast) || (cache.recording && raytrace.traceDepth == Zero<ASizeT>()))
        {
            return FogScattering();
        }
        const auto distance = outOfReach(raytrace.rayCast, x(hit.depth)) ? std::numeric_limits<Float>::max()
                                                                         : x(hit.depth);
        if (raytrace.spectralContext->heat)
        {
            // as warm as the air: it only takes from what the ray carries above or below the air's heat
            auto passed = FogScattering();
            if (const auto* const fog = configuration.sceneShader->getHeatFog())
            {
                const auto way = FogWay(*fog, raytrace.rayCast.ray, distance);
                passed.transmittance = way.transmittance();
                passed.middle = way.isFoggy() ? way.middle() : Zero<Float>();
                keepAirBefore(passed, whole, travelled, cache);
            }
            return passed;
        }
        auto scattering = scatterInFog(
            *configuration.sceneShader, raytrace, distance,
            configuration.fogSamples, configuration.visibilityCutoff, cache.fog, cache.statistics
        );
        keepAirBefore(scattering, whole, travelled, cache);
        return scattering;
    }

    void Raytracer::keepAirBefore(
        FogScattering& fog, const Raytrace& whole, const Float travelled, RaytracerCache& cache
    )
    {
        const auto distance = travelled + fog.middle;
        if (!(fog.middle > Zero<Float>()) || !airMayShow(whole, distance, cache))
        {
            return;
        }
        const auto veil = airAlong(whole, distance, cache);
        fog.before = veil.light * (One<Float>() - fog.transmittance);
        fog.light = fog.light * veil.transmittance;
        fog.expected *= veil.passed;
    }

    // A ray with a width, whose hits on cutouts (Mesh::setCutout) may cover a part of it only: each adds its light by
    // the share it covers, and the ray goes on behind it with the rest, as far as that counts in the image. The
    // coverages multiply, as if the holes of one leaf lay over those of the next at random. The denoiser's guides are
    // mixed the same way; the distance and the guides' depth are the nearest hit's, the pass index that of the hit
    // where half of the width is covered
    IlluminatedIntersection Raytracer::traceThroughCutouts(const Raytrace& raytrace, RaytracerCache& cache)
    {
        // the hit the ray goes on from, and the next one
        std::array<SceneIntersection, 2> hits;
        auto nearest = traceSurface(raytrace, cache, hits.data());
        // the fog up to each hit takes a part of all the light from there on and adds its own
        const auto* const foggy = cache.configuration.sceneShader->getFog();
        const auto fogToNearest =
            foggy ? fogAlong(raytrace, nearest, raytrace, Zero<Float>(), cache) : FogScattering();
        // (the air before each hit, from the ray's start; the background has its own)
        auto travelled = x(nearest.depth);
        if (!outOfReach(raytrace.rayCast, travelled) && airMayShow(raytrace, travelled, cache))
        {
            passThroughAir(raytrace, travelled, nearest.color, raytrace.features, cache);
        }
        auto rest = One<Float>() - hits[0].coverage;
        // a branch: nearly every hit covers the ray whole, or as much of it as counts in the image
        if (!(rest > Zero<Float>())
            || belowCutoff(raytrace.importance * rest, cache.configuration.visibilityCutoff))
        {
            if (foggy)
            {
                nearest.color = nearest.color * fogToNearest.transmittance;
                addFogLight(raytrace, fogToNearest, One<Float>(), nearest.color);
            }
            return nearest;
        }

        auto color = nearest.color * spectral::SpectralVector(hits[0].coverage);
        auto throughFog = fogToNearest.transmittance;
        if (foggy)
        {
            color = color * throughFog;
            addFogLight(raytrace, fogToNearest, One<Float>(), color);
        }
        if (raytrace.features)
        {
            raytrace.features->normal *= Float4(hits[0].coverage);
            raytrace.features->albedo *= Float4(hits[0].coverage);
        }
        auto behind = raytrace;
        auto distance = x(nearest.depth);
        for (auto layer = Zero<ASizeT>(); rest > Zero<Float>(); ++layer)
        {
            const auto& origin = hits[layer % hits.size()];
            auto& next = hits[(layer + One<ASizeT>()) % hits.size()];
            next.coverage = One<Float>();

            behind.rayCast = RayCast(
                Ray(origin.vertex, raytrace.rayCast.ray.direction), raytrace.rayCast.cullingMask,
                Size2(reinterpret_cast<ASizeT>(origin.object), reinterpret_cast<ASizeT>(origin.node)),
                behind.rayCast.maxDistance - distance
            );
            behind.within(raytrace);
            behind.cone = behind.cone.after(distance);
            takeWidth(behind);
            behind.originIntersection = &origin;
            behind.visibilityIndex = raytrace.visibilityIndex * rest;
            behind.importance = raytrace.importance * rest;
            behind.seed = deriveSeed(behind.seed, CutoutSeed);
            behind.passIndex = rest > Half<Float>() ? raytrace.passIndex : nullptr;
            auto features = PixelFeatures();
            behind.features = raytrace.features ? &features : nullptr;
            if (behind.passIndex)
            {
                // the background's, unless the ray hits something
                *behind.passIndex = Zero<UInt_32>();
            }

            auto hit = traceSurface(behind, cache, &next);
            distance = x(hit.depth);
            const auto before = travelled;
            travelled += distance;
            if (!outOfReach(behind.rayCast, distance) && airMayShow(raytrace, travelled, cache))
            {
                passThroughAir(raytrace, travelled, hit.color, behind.features, cache);
            }
            cache.statistics.secondaryRays += One<ASizeT>();
            cache.statistics.missedSecondaryRays += static_cast<ASizeT>(outOfReach(behind.rayCast, distance));

            // what lies behind this one takes no ray where it doesn't count: it takes the rest then
            const auto left = rest * (One<Float>() - next.coverage);
            const auto last = belowCutoff(raytrace.importance * left, cache.configuration.visibilityCutoff);
            const auto share = last ? rest : rest - left;
            if (foggy)
            {
                const auto fog = fogAlong(behind, hit, raytrace, before, cache);
                color += hit.color * (share * fog.transmittance * throughFog);
                addFogLight(raytrace, fog, rest * throughFog, color);
                throughFog *= fog.transmittance;
            }
            else
            {
                color += hit.color * spectral::SpectralVector(share);
            }
            if (raytrace.features)
            {
                raytrace.features->normal += features.normal * Float4(share);
                raytrace.features->albedo += features.albedo * Float4(share);
            }
            rest = last ? Zero<Float>() : left;
        }
        return {nearest.depth, color};
    }

    // The warm air of the plumes around a hit (HeatPlumes): faster air takes more, as wind does, and warmer air gives
    // the surface what it would take from one as much colder. Of each plume that has something there, where the way
    // to its source is free: what stands in between, a shelf above a heater, takes the warm air in its place
    static void warmByAir(
        const HeatPlumes& plumes, const SceneIntersection& intersection, const SceneShader& sceneShader,
        SurfaceHeat& surfaceHeat
    ) noexcept
    {
        constexpr auto NearlyAll = static_cast<Float>(0.999);
        auto excess = Zero<Float>();
        auto speed = Zero<Float>();
        for (auto block = Zero<ASizeT>(); block < plumes.blockCount(); ++block)
        {
            const auto air = plumes.at(block, intersection.vertex);
            // the lanes of the plumes that warm the air here, as bits
            auto warm = static_cast<UInt_32>(isNegative(air.excess > Float8(HeatPlumes::LeastExcess)));
            for (; warm != Zero<UInt_32>(); warm &= warm - One<UInt_32>())
            {
                const auto lane = static_cast<ASizeT>(std::countr_zero(warm));
                const auto toSource = plumes.source(block * Float8::SIZE + lane) - intersection.vertex;
                const auto distance = length3(toSource);
                const auto ray = RayCast(
                    Ray(intersection.vertex, toSource / Float4(distance)), cullingOrientationToMask(Zero<Int>()),
                    Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                    NearlyAll * distance
                );
                SceneIntersection blocker;
                if (!outOfReach(ray, sceneShader.findAnyIntersection(ray, &intersection, blocker)))
                {
                    continue;
                }
                excess += air.excess[lane];
                speed = max(speed, air.speed[lane]);
            }
        }
        if (!(excess > Zero<Float>()))
        {
            return;
        }
        auto& balance = surfaceHeat.balance;
        balance.convection += HeatSurroundings::ConvectionPerWind * speed;
        surfaceHeat.power += balance.convected(balance.air - excess) * excess;
    }

    Raytracer::HeatSheet Raytracer::heatSheetAt(
        const SceneIntersection& intersection, const SurfaceHeat& surfaceHeat, const Float unitsPerMeter,
        const Float air
    )
    {
        auto sheet = HeatSheet();
        sheet.conduction = surfaceHeat.conduction;
        // (what has a temperature behind it isn't a sheet)
        if (!sheet.conduction.conducts() || surfaceHeat.balance.conductance > Zero<Float>())
        {
            return sheet;
        }
        const auto distance = farSideOf(intersection, sheet.farSide);
        const auto given = surfaceHeat.conduction.thickness;
        const auto solid = !(given < std::numeric_limits<Float>::max());
        auto thickness = given;
        if (distance < std::numeric_limits<Float>::max())
        {
            // A hull whose other side is farther away than its material goes is hollow: that side has a hull of its own
            constexpr auto HullsApart = static_cast<Float>(1.5);
            thickness = distance / unitsPerMeter;
            if (!solid)
            {
                if (thickness > HullsApart * given)
                {
                    return sheet;
                }
                // (a wall may be modelled as thin as paper: it is as thick as it is said to be)
                thickness = max(thickness, given);
            }
        }
        else if (solid)
        {
            // open and solid: the ground
            return sheet;
        }
        sheet.conduction.thickness = thickness;
        sheet.farShare = sheet.conduction.farShare(surfaceHeat.balance.losses(air));
        sheet.conduction.thickness = Half<Float>() * thickness;
        return sheet;
    }

    Float Raytracer::absorbedAt(
        SceneIntersection& point, const Raytrace& lightRay, const Float maxDistance, RaytracerCache& cache
    )
    {
        // of the sun's light a pane of glass takes about a tenth
        constexpr auto TransmissiveAbsorptance = static_cast<Float>(0.1);
        const auto& configuration = cache.configuration;
        const auto& sceneShader = *configuration.sceneShader;
        const auto& light = *lightRay.spectralContext;
        // every object that is shaded is an ObjectShader
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        const auto& objectShader = *static_cast<const ObjectShader*>(point.object);
        const auto material = objectShader.shade(point, light);
        const auto absorptance = spectral::spectralMax(material.transmittance) > Zero<Float>()
                                     ? spectral::SpectralVector(TransmissiveAbsorptance)
                                     : max(
                                         One<spectral::SpectralVector>() - material.diffusion.data
                                         - (material.reflectance * material.specular).data,
                                         Zero<spectral::SpectralVector>()
                                     );
        // seen along its normal from outside
        point.smoothedNdotI = NegativeOne<Float4>();
        point.reflectedDirection = point.smoothedNormal;
        auto pointRay = lightRay;
        pointRay.rayCast = RayCast(
            Ray(point.vertex, -point.smoothedNormal), lightRay.rayCast.cullingMask, Zero<Size2>(),
            lightRay.rayCast.maxDistance
        );
        const auto gathers =
            configuration.diffuseSamples > Zero<ASizeT>() && lightRay.traceDepth < configuration.maxTraceDepth;
        SceneIntersection smooth;
        const auto& lit = asLit(point, -point.smoothedNormal, smooth);
        const auto lighting = sceneShader.sampleLighting(
            pointRay, SceneShader::adaptedVisibilityCutoff(configuration.visibilityCutoff, lightRay.importance),
            One<Float>(), brdf::SpecularFresnel(), lit, configuration.areaLightRays, Zero<ASizeT>(),
            lightRay.diffuseBounce ? configuration.manyLightSamples : Zero<ASizeT>(), cache.shadowCache,
            cache.statistics, gathers ? configuration.diffuseSamples : Zero<ASizeT>()
        );
        auto irradiance = lighting.diffuse;
        if (cache.daylight)
        {
            irradiance += sceneShader.sunlight(pointRay, lit, *cache.daylight, cache.shadowCache, cache.statistics);
        }
        if (gathers)
        {
            irradiance += gatherIrradiance(
                LambertLobe(point.smoothedNormal), point, point.surfaceNormal, pointRay, maxDistance,
                configuration.diffuseSamples, lightRay.visibilityIndex, lightRay.importance, WarmthRaySeeds,
                WarmthRaySequenceSeed, cache
            );
        }
        // the irradiance per pi: a white surface's radiance
        auto arriving = irradiance * ReciprocalPi<spectral::SpectralVector>();
        if (!gathers)
        {
            arriving += lighting.ambient;
        }
        constexpr auto Lanes = static_cast<Float>(spectral::SPECTRAL_SAMPLES);
        return horizontalSum(absorptance * arriving.data) / Lanes;
    }

    Float Raytracer::absorbedLight(
        const Raytrace& raytrace, const SpectralContext& light, const SurfaceHeat& surfaceHeat,
        const HeatSheet& sheet, RaytracerCache& cache, const SceneIntersection& intersection, const Float viewDistance
    )
    {
        const auto& surroundings = raytrace.spectralContext->heat->getHeatSurroundings();
        const auto losses = surfaceHeat.balance.losses(surroundings.air);
        // (without losses it would never settle: at once then)
        const auto conducts = sheet.conduction.conducts() && losses > Zero<Float>();
        // What the light of a white radiance brings, in watts: where it warms the surface by less than these kelvins,
        // as in most rooms (500 lux: half a kelvin), fewer samples are enough. (Not by what the first of them find: the
        // light that these miss, a small one or beyond a shadow's edge, would be missing then)
        const auto watts = wattsPerLux() * surroundings.illuminance;
        constexpr auto WarmingOfAll = static_cast<Float>(2);
        constexpr auto LeastSamples = static_cast<Float>(4);
        const auto most = static_cast<Float>(
            (SceneShader::areaLightSamples(cache.configuration.warmingLightRays, raytrace.visibilityIndex)
                + One<ASizeT>()) / Two<ASizeT>()
        );
        const auto enough = clamp(most * watts / (WarmingOfAll * losses), min(LeastSamples, most), most);
        // Each sample is a time and a point, with one shadow ray per area light and one diffuse ray: half as many as
        // the shadow rays alone would be. Of the diffuse rays' hits, whose light is averaged anyway, one at the hit
        // itself; without samples (Whitted) the light of now at the hit
        const auto whitted = cache.configuration.warmingLightRays == Zero<ASizeT>();
        const auto samples =
            raytrace.diffuseBounce || whitted
                ? One<ASizeT>()
                : static_cast<ASizeT>(std::ceil(enough));
        const auto spreads = conducts && !raytrace.diffuseBounce && !whitted;

        auto lightRay = raytrace;
        lightRay.spectralContext = &light;
        lightRay.features = nullptr;
        lightRay.passIndex = nullptr;
        lightRay.fog = nullptr;
        // the light's rays by their own counts, one per sample: what they find weighs them by these
        auto& configuration = cache.configuration;
        const auto areaLightRays = configuration.areaLightRays;
        const auto diffuseSamples = configuration.diffuseSamples;
        configuration.areaLightRays = whitted ? Zero<ASizeT>() : One<ASizeT>();
        configuration.diffuseSamples = whitted ? Zero<ASizeT>() : min(diffuseSamples, One<ASizeT>());
        const auto maxDistance = raytrace.rayCast.maxDistance - viewDistance;
        // The bumps of a point's material turn it to the light or away from it as far as the heat hasn't walked across
        // them: a boulder has a warm side and a cold one, a pebble's are one temperature within minutes
        const auto bend = [&intersection](SceneIntersection& point, const Float walked)
        {
            point.width = max(intersection.width, walked);
            // every object that is shaded is an ObjectShader
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            static_cast<const ObjectShader*>(point.object)->bendNormal(point, -point.smoothedNormal);
        };

        // the numbers of 8 samples: their times, their places (two) and their sides
        constexpr ASizeT Dimensions = 4;
        alignas(YMM_ALIGNMENT) std::array<std::array<Float, Float8::SIZE>, Dimensions> numbers{};
        const auto numbersSeed = deriveSeed(raytrace.strataSeed, WarmthSequenceSeed);
        Float8 delays;
        auto walked = Zero<Float8>();
        Float8 across;
        Float8 along;
        auto gathered = Zero<Float>();
        auto found = Zero<ASizeT>();
        Daylight daylight;
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % Float8::SIZE;
            if (lane == Zero<ASizeT>() && !whitted)
            {
                for (auto at = Zero<ASizeT>(); at < min(Float8::SIZE, samples - sample); ++at)
                {
                    const auto point = shading::scrambledSobolPoint(
                        numbersSeed, stratifiedIndex(raytrace.stratum, samples, sample + at)
                    );
                    for (auto dimension = Zero<ASizeT>(); dimension < Dimensions; ++dimension)
                    {
                        numbers[dimension][at] = point[dimension];
                    }
                }
                if (conducts)
                {
                    delays = sheet.conduction.delays(Float8(numbers[0].data()), losses);
                    // the spread's normal distribution (Box and Muller 1958)
                    walked = sheet.conduction.spreads(delays) * Float8(surroundings.unitsPerMeter);
                    const auto radii = walked
                        * sqrt(log(One<Float8>() - Float8(numbers[1].data())) * NegativeOne<Float8>()
                            * Two<Float8>());
                    Float8 sine, cosine;
                    sincos(Float8(numbers[2].data()) * (Two<Float8>() * Pi<Float8>()), sine, cosine);
                    across = radii * cosine;
                    along = radii * sine;
                }
            }
            const auto onFarSide = !whitted && numbers[3][lane] < sheet.farShare;
            auto point = onFarSide ? sheet.farSide : intersection;
            if (spreads && !moveAlong(point, across[lane], along[lane]))
            {
                // no surface there: its heat stays where there is one (the edge of an object keeps more of its own)
                continue;
            }
            ++found;
            bend(point, walked[lane]);
            if (light.skyCourse)
            {
                daylight = light.skyCourse->ago(conducts && !whitted ? delays[lane] : Zero<Float>());
                cache.daylight = &daylight;
            }
            lightRay.seed = deriveSeed(raytrace.seed, WarmthSampleSeeds + static_cast<UInt_32>(sample));
            lightRay.stratum = static_cast<UInt_32>(stratifiedIndex(raytrace.stratum, samples, sample));
            gathered += absorbedAt(point, lightRay, maxDistance, cache);
        }
        if (found == Zero<ASizeT>())
        {
            auto point = intersection;
            bend(point, Zero<Float>());
            if (light.skyCourse)
            {
                daylight = light.skyCourse->ago(Zero<Float>());
                cache.daylight = &daylight;
            }
            gathered = absorbedAt(point, lightRay, maxDistance, cache);
            found = One<ASizeT>();
        }
        cache.daylight = nullptr;
        configuration.areaLightRays = areaLightRays;
        configuration.diffuseSamples = diffuseSamples;
        return gathered / static_cast<Float>(found) * watts;
    }

    ARCH_NOINLINE Raytracer::Warmth Raytracer::warmthOf(
        const Raytrace& raytrace, const ObjectShader& objectShader, const SurfaceHeat& surfaceHeat,
        const spectral::SpectralVector& emitted, RaytracerCache& cache, const BRDFParameters& brdf
    )
    {
        auto warmth = Warmth();
        if (surfaceHeat.held)
        {
            return warmth;
        }
        const auto& heat = *raytrace.spectralContext->heat;
        auto kelvin = surfaceHeat.temperature(Zero<Float>());
        // (a lamp's glowing object would find its own light at its surface: it has its power's warmth alone.) Of the
        // hundreds of diffuse rays' hits one of four takes the light, its emittance as much stronger
        constexpr UInt_32 DiffuseHits = 4;
        constexpr UInt_32 WarmthSeed = 0x3ea7u;
        const auto taken =
            !raytrace.diffuseBounce || deriveSeed(raytrace.seed, WarmthSeed) % DiffuseHits == Zero<UInt_32>();
        const auto& surroundings = heat.getHeatSurroundings();
        auto smooth = brdf.intersection;
        smooth.smoothedNormal = brdf.unbentNormal;
        smooth.reflectAlong(raytrace.rayCast.ray.direction);
        const auto sheet =
            taken ? heatSheetAt(smooth, surfaceHeat, surroundings.unitsPerMeter, surroundings.air) : HeatSheet();
        warmth.farShare = sheet.farShare;
        if (const auto* const light = objectShader.getEmittedLight() || !taken ? nullptr : heat.getLight())
        {
            const auto absorbed =
                absorbedLight(raytrace, *light, surfaceHeat, sheet, cache, smooth, brdf.viewDistance);
            if (absorbed > Zero<Float>())
            {
                const auto lit = surfaceHeat.temperature(absorbed);
                warmth.emittance = (heat.blackbody(lit) - heat.blackbody(kelvin)) * emitted
                    * (raytrace.diffuseBounce ? static_cast<Float>(DiffuseHits) : One<Float>());
                kelvin = lit;
            }
        }
        // its base sends it back, which gets what the specular lobe leaves (traceDiffuseReflection, applyBRDF): the
        // emissivity towards the ray counts it already
        const auto left = max(
            uniformDiffuseShare(brdf) * brdf.diffuseCoupling, spectral::SpectralVector(static_cast<Float>(0.01))
        );
        warmth.reemission =
            spectral::Spectrum{emitted / left * spectral::SpectralVector(surfaceHeat.radiatedShare(kelvin))};
        return warmth;
    }

    // checks intersections, applies lighting and texturing and shoots secondary rays
    IlluminatedIntersection
    Raytracer::traceSurface(const Raytrace& raytrace, RaytracerCache& cache, SceneIntersection* const partialHit)
    {
        BRDFParameters brdf;

        // Find the nearest intersection
        const auto intersectionStart = __rdtsc();
        brdf.viewDistance = cache.configuration.sceneShader->findNearestIntersection(
            raytrace.rayCast, raytrace.originIntersection, brdf.intersection
        );
        // (three time stamps per surface, the middle one for both intervals: each takes some 20 cycles, and only the
        // Metrics panel shows the two sums)
        const auto shadingStart = __rdtsc();
        cache.statistics.intersectionTicks += shadingStart - intersectionStart;

        // a thermal camera's ray: objects glow by their temperatures, and nothing else is light (a branch here and
        // there below: the rest is the same for all surfaces that reflect)
        const auto& heat = raytrace.spectralContext->heat;

        if (outOfReach(raytrace.rayCast, brdf.viewDistance))
        {
            if (heat)
            {
                // with the sun's disc for the rays that smooth mirrors sent alone: a glossy or diffuse ray in ten
                // thousand would find it, 400 times as bright as all else, for a hundredth of a degree
                const auto& direction = raytrace.rayCast.ray.direction;
                const auto beyond = heat->backgroundExcess(
                    direction, vectorization::abs(raytrace.cone.angle()), raytrace.glossy || raytrace.diffuseBounce,
                    cache.configuration.sceneShader
                        ->backgroundQuery(direction, *raytrace.spectralContext, Zero<Float>(), false,
                                          raytrace.rayCast.ray.origin).from
                );
                const auto& discs = raytrace.spectralContext->discs;
                return {
                    raytrace.rayCast.maxDistance,
                    discs.empty() || raytrace.glossy || raytrace.diffuseBounce
                        ? beyond
                        : beyond + discLight(raytrace, *cache.configuration.sceneShader)
                };
            }
            // the sky of the time that is looked for
            if (cache.daylight)
            {
                return {raytrace.rayCast.maxDistance, cache.daylight->radiance(raytrace.rayCast.ray.direction)};
            }
            // an image filtered over the ray's cone, but at its point for a ray that shares the background with the
            // shadow rays of the hit it left: its weight is for the light in its direction alone, and the light of a
            // small sun spread over the cone would count beside theirs
            auto background = cache.configuration.sceneShader->sampleBackground(
                raytrace.rayCast.ray.direction, *raytrace.spectralContext,
                raytrace.lightShare ? Zero<Float>() : vectorization::abs(raytrace.cone.angle()),
                raytrace.glossy || raytrace.diffuseBounce || raytrace.lightShare != nullptr,
                raytrace.rayCast.ray.origin
            );
            // stars that smooth glass or a mirror shows: every pixel would have the pane's guides alone, and each star
            // would be the outlier that the denoiser spreads over the pane. By their light as a display encodes it,
            // roughly: the difference that shows between two dark pixels counts
            if (raytrace.features && cache.configuration.sceneShader->getBackgroundShader()
                && cache.configuration.sceneShader->getBackgroundShader()->showsPoints())
            {
                const auto shown = raytrace.spectralContext->signal.displayOf(background).value;
                raytrace.features->albedo =
                    zeroW(vectorization::sqrt(min(max(shown, Zero<Float4>()), One<Float4>())));
            }
            // the discs of directional lights (a sky's sun), whose light glossy and diffuse rays take as the lights',
            // as do the rays that carry them on through transmissive surfaces: the lights' shadow rays pass those too
            // (and with photons those that smooth mirrors sent on from a diffuse surface: the light is theirs)
            if (!raytrace.glossy && !raytrace.lightShare && !raytrace.spectralContext->discs.empty()
                && !(raytrace.causticPath && leavesToPhotons(raytrace)))
            {
                background += discLight(raytrace, *cache.configuration.sceneShader);
            }
            // and an environment light's shadow rays at the hit such a ray left take their share of the background
            if (raytrace.lightShare)
            {
                background = background * raytrace.lightShare->backgroundWeight();
            }
            return {raytrace.rayCast.maxDistance, background};
        }

        // Sample surface properties and lighting at the intersection. (The rays it traces on the way, those that tell
        // how warm a surface is, count their own time: what they added isn't this surface's)
        const auto ticksBefore = cache.statistics.intersectionTicks + cache.statistics.shadingTicks;

        assert(brdf.intersection.object);
        // every object that is shaded is an ObjectShader
        assert(dynamic_cast<const ObjectShader*>(brdf.intersection.object));
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        const auto& objectShader = *static_cast<const ObjectShader*>(brdf.intersection.object);
        if (raytrace.passIndex)
        {
            *raytrace.passIndex = objectShader.getPassIndex();
        }

        // The ray's footprint in the textures, where the hit's material samples any or a normal map may bend its normal
        // (a facet's of one of its file's materials, which count from 1). A diffuse ray's hit keeps the map's normal at
        // its point: there are many of them, and their light is averaged anyway
        if (raytrace.cone.hasExtent())
        {
            const auto mapsNormals = brdf.intersection.material != Zero<UInt_32>() && !raytrace.diffuseBounce
                && objectShader.hasImageMaps();
            if (mapsNormals || objectShader.samplesImagesAt(brdf.intersection))
            {
                brdf.intersection.textureFootprint = coneAtHit(raytrace, brdf).footprint(
                    raytrace.rayCast.ray.direction, brdf.intersection.surfaceNormal, differentialsOf(raytrace, brdf)
                );
            }
            if (mapsNormals && objectShader.filterNormal(brdf.intersection))
            {
                brdf.intersection.reflectAlong(raytrace.rayCast.ray.direction);
            }
            // (the light in water is a net as fine as the ray can see it: SpectralContext::causticNets)
            if (raytrace.spectralContext->causticNets || objectShader.takesWidthAt(brdf.intersection))
            {
                brdf.intersection.width = widthAcross(
                    coneAtHit(raytrace, brdf), raytrace.rayCast.ray.direction, brdf.intersection.surfaceNormal
                );
            }
        }
        // the material's own normal, on top of a mesh's normal map
        brdf.unbentNormal = brdf.intersection.smoothedNormal;
        objectShader.bendNormal(brdf.intersection, raytrace.rayCast.ray.direction);

        // a glossy reflection gets an area light by its highlight: the light's emissive object would add it twice,
        // unless the reflection weighs it against the highlight's shadow rays. Where the emitter doesn't emit (a box
        // light's faces that don't, a spot's housing around its opening), it is a surface like any other. The rays
        // that carry a diffuse or glossy ray on through transmissive surfaces (Raytrace::lightShare) find the
        // emitter for it: the hit's shadow rays pass those surfaces too, so the emitter adds nothing, or what the
        // glossy ray's weight against them leaves of its emittance (the weight at the hit it left, taken here: the
        // surfaces on the way back take their share of it).
        auto emitterWeight = One<Float>();
        const auto sharesEmitter = !heat && (raytrace.glossy || raytrace.lightShare) && objectShader.isLightEmitter()
            && objectShader.emitsAt(brdf.intersection);
        // the light that glass or a mirror sent on to a diffuse surface is the photons' (SpectralContext::caustics)
        if (!heat && raytrace.causticPath && leavesToPhotons(raytrace) && objectShader.isLightEmitter()
            && objectShader.emitsAt(brdf.intersection))
        {
            return {brdf.viewDistance, spectral::Spectrum::zero()};
        }
        if (sharesEmitter)
        {
            if (raytrace.weighsEmitters)
            {
                return {brdf.viewDistance, spectral::Spectrum::zero(), objectShader.getEmittedLight()};
            }
            // (behind glass that bends the light, with photons, all of it for a glossy ray: the shadow rays of its hit
            // don't pass there)
            emitterWeight = raytrace.lightShare ? raytrace.lightShare->emitterWeight(
                                                      *objectShader.getEmittedLight(), brdf.intersection.vertex,
                                                      raytrace.bent
                                                  )
                                                : Zero<Float>();
            if (!(emitterWeight > Zero<Float>()))
            {
                return {brdf.viewDistance, spectral::Spectrum::zero()};
            }
        }
        SurfaceHeat surfaceHeat;
        if (heat)
        {
            const auto& surroundings = heat->getHeatSurroundings();
            surfaceHeat = objectShader.surfaceHeatAt(brdf.intersection, surroundings);
            // a branch: few scenes have plumes
            if (surroundings.plumes && !surfaceHeat.held)
            {
                warmByAir(*surroundings.plumes, brdf.intersection, *cache.configuration.sceneShader, surfaceHeat);
            }
            brdf.surface = objectShader.shadeHeat(brdf.intersection, *raytrace.spectralContext, surfaceHeat);
        }
        else
        {
            brdf.surface = objectShader.shade(brdf.intersection, *raytrace.spectralContext);
        }
        // the glowing object of a light with a spectrum of its own (not RGB) or a measured gel shows that spectrum, not
        // its colour's upsampling: its emittance channel is the light's colour times its radiance, the light's
        // emittance its radiance already (box, spot, disc, tube and form lights) or a sphere's intensity over its cross
        // section
        const auto* const emittedLight = heat ? nullptr : objectShader.getEmittedLight();
        if (emittedLight
            && (emittedLight->kind != EmitterKind::RGB || emittedLight->gelSpectrum)
            && spectral::spectralMax(brdf.surface.emittance) > Zero<Float>())
        {
            const auto& context = *raytrace.spectralContext;
            const auto lightIndex = cache.configuration.sceneShader->lightIndexOf(*emittedLight);
            const auto crossSection = Pi<Float>() * emittedLight->radius * emittedLight->radius;
            const auto perArea = crossSection > Zero<Float>() ? One<Float>() / crossSection : One<Float>();
            // the context's spectrum of the light; a branch, not a select: only a light that isn't the scene's (a
            // context without lights) computes its own
            if (lightIndex < context.lightEmittance.size())
            {
                brdf.surface.emittance = context.lightEmittance[lightIndex] * perArea;
            }
            else
            {
                brdf.surface.emittance = context.emittanceOf(*emittedLight) * perArea;
            }
        }
        // a spot light's opening glows by the direction: the emitter where the ray, traced on into the hull, meets it
        if (emittedLight && emittedLight->isSpot())
        {
            const auto& spot = *emittedLight->spot;
            const auto view = spot.openingView(
                brdf.intersection.vertex - emittedLight->position, raytrace.rayCast.ray.direction,
                raytrace.rayCast.ray.origin - emittedLight->position
            );
            brdf.surface.emittance = brdf.surface.emittance
                * SceneShader::openingShare(
                    spot, view, raytrace.spectralContext->hullReflectanceOf(spot).data,
                    *raytrace.spectralContext
                );
        }
        // a photometric light's opening too: its profile's radiance towards where the ray comes from
        else if (emittedLight && emittedLight->isPhotometric())
        {
            brdf.surface.emittance =
                openingEmittance(brdf.surface.emittance, *emittedLight, raytrace.rayCast.ray.direction);
        }
        // an image on a box, disc or tube light: its factor at the hit; a honeycomb's by the direction
        else if (emittedLight && emittedLight->surface)
        {
            brdf.surface.emittance = surfaceEmittance(
                brdf.surface.emittance, *emittedLight, brdf.intersection.vertex, raytrace.rayCast.ray.direction,
                *raytrace.spectralContext
            );
        }
        // an emitter found for a glossy ray behind transmissive surfaces: its share of the emittance, nothing else
        if (sharesEmitter)
        {
            return {brdf.viewDistance, brdf.surface.emittance * spectral::SpectralVector(emitterWeight)};
        }

        // Glass within glass: a ray inside an object meets the front face of what lies in there, and a surface's
        // indices against the medium on its other side, not against air (a branch: few rays are inside anything)
        auto faceCulling = raytrace.rayCast.cullingMask;
        auto entersWithin = false;
        if (raytrace.media)
        {
            entersWithin =
                raytrace.media->meet(reinterpret_cast<ASizeT>(brdf.intersection.object), brdf.surface);
            if (entersWithin)
            {
                faceCulling = cullingOrientationToMask(NegativeOne<Int>());
            }
        }

        // Whitted raytracing part, reflection and transmission
        const auto transmittedDirection = refract(
            faceCulling, raytrace.rayCast.ray.direction, brdf.intersection.smoothedNormal,
            brdf.intersection.smoothedNdotI, brdf.surface.refractionEta
        );

        // (inside glass or water a ray sees where it leaves them, and the outside of what lies in there)
        const auto leavingMaterial = !entersWithin
            && ((frontfaceCulled(raytrace.rayCast) && objectShader.mayTransmit())
                || (notCulled(raytrace.rayCast) && isNegative(-brdf.intersection.smoothedNdotI)));

        auto totalInternalReflection = allTrue3(!transmittedDirection);
        // One Fresnel reflectance for the whole specular lobe, its highlights and reflections alike: Schlick's of the
        // specular channel on an opaque surface (a measured metal's with its edge term), the indices' at a dielectric
        // interface (the side the ray comes from first), times the reflectance channel as the lobe's weight
        const auto interfaceEta =
            select(leavingMaterial, yxwz(brdf.surface.refractionEta), brdf.surface.refractionEta);
        const auto transmissive = spectral::spectralMax(brdf.surface.transmittance) > Zero<Float>();
        // a dispersive dielectric: each wavelength's indices, a facet's Fresnel reflectance per wavelength (some
        // reflect totally where others pass); the ray's light reflects totally where all of its lanes' does
        const auto dispersive = transmissive && brdf.surface.dispersive;
        const auto dispersed = dispersive ? DispersedIndices::of(brdf.surface.refractionIndices, leavingMaterial)
                                          : DispersedIndices{};
        if (dispersive)
        {
            totalInternalReflection =
                (dispersed.refractingLanes(x(abs(brdf.intersection.smoothedNdotI))) & raytrace.lanes)
                == Zero<UInt_32>();
        }
        brdf.fresnel = brdf::surfaceFresnel(brdf.surface, transmissive, interfaceEta, dispersed);
        // a thin film on the dielectric: what its two sides reflect interferes (a film doesn't bend the rays)
        if (transmissive)
        {
            if (const auto film = objectShader.filmAt(brdf.intersection, *raytrace.spectralContext))
            {
                brdf.fresnel = brdf.fresnel.filmed(*film);
            }
        }
        brdf.reflectanceCoefficient = brdf.fresnel.reflectance(abs(brdf.intersection.smoothedNdotI));
        const auto maxDistance = raytrace.rayCast.maxDistance - brdf.viewDistance;

        // A rough dielectric whose refracted lobe is wider than a mirror's reflects and refracts through sampled
        // microfacet normals, each with its own Fresnel reflectance (Walter et al. 2007). A narrower refracted lobe
        // refracts as a mirror (as reflections do up to MirrorRoughness), both lobes with the smooth surface's Fresnel.
        const auto roughInterface = !totalInternalReflection
            && cache.configuration.glossySamples > Zero<ASizeT>()
            && transmissive
            && brdf::refractedLobeRoughness(x(brdf.surface.roughness), x(interfaceEta)) > brdf::MirrorRoughness;
        const auto* const microfacetEta = roughInterface ? &interfaceEta : nullptr;

        // the diffuse base under the specular lobe (Kelemen and Szirmay-Kalos 2001): it gets what the lobe leaves of
        // the light at the light's direction (sampleLighting, traceDiffuseReflection) and reflects what the lobe leaves
        // at the view direction, per what it leaves of light from all directions, so that both reflect at most the
        // light
        if (brdf.fresnel.reflects() && spectral::spectralMax(brdf.surface.diffusion) > Zero<Float>())
        {
            const auto viewShare = One<spectral::SpectralVector>() - brdf.fresnel.directionalAlbedo(
                x(abs(brdf.intersection.smoothedNdotI)), x(brdf.surface.roughness)
            );
            brdf.diffuseCoupling = viewShare / max(uniformDiffuseShare(brdf), Epsilon<spectral::SpectralVector>());
        }

        // what the light warms the surface by, its emittance alone, and what it sends back of its surroundings' heat
        // (below, after the denoiser's guides)
        auto warmth = Warmth();
        if (heat)
        {
            const auto emitted = emittedShare(brdf, cache.configuration);
            brdf.surface.emittance = brdf.surface.emittance * emitted;
            if (!transmissive)
            {
                warmth = warmthOf(raytrace, objectShader, surfaceHeat, emitted, cache, brdf);
            }
        }

        // the area lights weigh the shadow rays of their highlights against the glossy rays
        const auto glossyRays = cache.configuration.areaLightRays > Zero<ASizeT>()
                                    ? glossyRaysOf(raytrace, maxDistance, cache.configuration, brdf)
                                    : Zero<ASizeT>();
        const auto adapted_visibility_cutoff = SceneShader::adaptedVisibilityCutoff(
            cache.configuration.visibilityCutoff, raytrace.importance);
        // many lights are sampled where a diffuse ray's hit adds to the irradiance of the hit it came from
        const auto pointLightSamples =
            raytrace.diffuseBounce ? cache.configuration.manyLightSamples : Zero<ASizeT>();
        const auto diffuseRays = diffuseRaysOf(raytrace, maxDistance, cache.configuration, brdf);
        // (a diffuse ray's hits add to a mean over many of them: which facet lies in its own shadow doesn't show)
        SceneIntersection smooth;
        const auto& lit = heat || raytrace.diffuseBounce
                              ? brdf.intersection
                              : asLit(brdf.intersection, raytrace.rayCast.ray.direction, smooth);
        brdf.lighting = heat ? LightShading(spectral::Spectrum::zero())
                             : cache.configuration.sceneShader->sampleLighting(
                                 raytrace, adapted_visibility_cutoff, x(brdf.surface.roughness), brdf.fresnel,
                                 lit, cache.configuration.areaLightRays, glossyRays, pointLightSamples,
                                 cache.shadowCache, cache.statistics, diffuseRays,
                                 cache.configuration.areaLightFirstRays
                             );

        if (cache.daylight && !heat)
        {
            brdf.lighting.diffuse += cache.configuration.sceneShader->sunlight(
                                         raytrace, lit, *cache.daylight, cache.shadowCache,
                                         cache.statistics
                                     )
                * uniformDiffuseShare(brdf);
        }

        const auto tracedTicks = cache.statistics.intersectionTicks + cache.statistics.shadingTicks - ticksBefore;
        cache.statistics.shadingTicks += __rdtsc() - shadingStart - tracedTicks;

        // the denoiser's guides: this hit's, unless a smooth mirror or glass passes them on to the hit whose image it
        // shows (glass: the refracted one)
        auto* reflectedFeatures = static_cast<PixelFeatures*>(nullptr);
        auto* transmittedFeatures = static_cast<PixelFeatures*>(nullptr);
        if (raytrace.features)
        {
            auto& features = *raytrace.features;
            const auto facesViewer = brdf.intersection.smoothedNdotI < Zero<Float4>();
            // (heat walks across the bumps, so they are no edges of the temperatures)
            const auto normal =
                surfaceHeat.conduction.conducts() ? brdf.unbentNormal : brdf.intersection.smoothedNormal;
            features.normal = zeroW(select(facesViewer, normal, -normal));
            // the diffusion's RGB, the same at every hero wavelength (the pixels' wavelengths vary in previews)
            features.albedo = zeroW(
                heat ? raytrace.spectralContext->signal.displayOf(brdf.surface.emittance + heat->surroundings()).value
                : cache.albedoContext
                    ? cache.albedoContext->signal
                          .displayOf(objectShader.diffusionAt(brdf.intersection, *cache.albedoContext))
                          .value
                    : objectShader.sampleDiffusion(brdf.intersection)
            );
            features.depth += brdf.viewDistance;
            if (!(spectral::spectralMax(brdf.surface.diffusion) > Zero<Float>()))
            {
                if (const auto transmits = transmissive && !totalInternalReflection; transmits && !microfacetEta)
                {
                    transmittedFeatures = raytrace.features;
                }
                else if (!transmits && !(x(brdf.surface.roughness) > brdf::MirrorRoughness))
                {
                    reflectedFeatures = raytrace.features;
                }
            }
        }

        if (heat)
        {
            // not in the guides: what a shadow's edge does to the temperature is noise to them, as light is, and a
            // metal's trace of warmth would hide what it mirrors
            brdf.surface.emittance += warmth.emittance;
            brdf.surface.diffusion += warmth.reemission;
            if (warmth.farShare > Zero<Float>())
            {
                // (the translucency is the far side's share of all that the diffusion sends on: applyBRDF)
                brdf.surface.translucency = spectral::Spectrum{
                    warmth.reemission.data * spectral::SpectralVector(warmth.farShare)
                    / max(brdf.surface.diffusion.data, Epsilon<spectral::SpectralVector>())
                };
            }
        }

        // the primary ray of an irradiance record needs the diffuse rays only
        const auto recording = cache.recording && raytrace.traceDepth == Zero<ASizeT>();
        if (!recording)
        {
            if (brdf.surface.subsurfaceMethod == SubsurfaceMethod::RandomWalk)
            {
                traceSubsurfaceWalk(raytrace, diffuseRays, cache, brdf);
            }
            else
            {
                traceSubsurface(raytrace, diffuseRays, cache, brdf);
            }
            traceTranslucency(raytrace, maxDistance, diffuseRays, cache, brdf);
        }
        traceDiffuseReflection(raytrace, maxDistance, cache, brdf);
        if (heat && raytrace.diffuseBounce)
        {
            traceHeatBounce(raytrace, maxDistance, cache, brdf);
        }
        if (recording)
        {
            return {brdf.viewDistance, spectral::Spectrum::zero()};
        }
        traceReflection(raytrace, maxDistance, microfacetEta, reflectedFeatures, cache, brdf);
        traceTransmission(
            raytrace, maxDistance, leavingMaterial, transmittedDirection, totalInternalReflection, microfacetEta,
            transmittedFeatures, cache, brdf
        );

        // a branch: few hits are a cutout's edge
        if (brdf.intersection.coverage < One<Float>())
        {
            assert(partialHit);
            *partialHit = brdf.intersection;
        }
        auto color = brdf::applyBRDF(brdf);
        if (heat)
        {
            color *= heat->passedByAir(brdf.viewDistance);
        }
        return {brdf.viewDistance, color};
    }

    void Raytracer::traceReflection(
        const Raytrace& incidentRaytrace, const Float maxDistance, const Float4* const microfacetEta,
        PixelFeatures* const features, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        // would still be visible but tracing is not wanted any more
        if (incidentRaytrace.traceDepth >= cache.configuration.maxTraceDepth || maxDistance <= Zero<Float>())
        {
            brdf.lighting.reflected = spectral::Spectrum::zero();
            return;
        }

        // check whether it would even make a difference in the image
        const auto reflectionWeight = reflectionWeightOf(brdf, incidentRaytrace);
        const auto reflectionVisibilityIndex = incidentRaytrace.visibilityIndex * reflectionWeight;
        const auto reflectionImportance = incidentRaytrace.importance * reflectionWeight;
        if (belowCutoff(reflectionImportance, cache.configuration.visibilityCutoff))
        {
            brdf.lighting.reflected = spectral::Spectrum::zero();
            return;
        }

        // without distribution ray tracing (glossySamples 0), a rough surface reflects one mirror ray too
        const auto roughness = x(brdf.surface.roughness);
        const auto rough = roughness > brdf::MirrorRoughness;
        if (rough && cache.configuration.glossySamples > Zero<ASizeT>())
        {
            traceGlossyReflection(
                incidentRaytrace, maxDistance, reflectionVisibilityIndex, reflectionImportance, roughness,
                microfacetEta, cache, brdf
            );
            return;
        }

        const auto reflectedRay = Ray(brdf.intersection.vertex, brdf.intersection.reflectedDirection);
        const auto reflectedRayCast = RayCast(
            reflectedRay, incidentRaytrace.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(brdf.intersection.object), reinterpret_cast<ASizeT>(brdf.intersection.node)),
            maxDistance
        );
        auto reflectedRaytrace = Raytrace(
            reflectedRayCast, &brdf.intersection, incidentRaytrace.traceDepth + One<ASizeT>(),
            reflectionVisibilityIndex, incidentRaytrace.spectralContext,
            reflectionSeed(incidentRaytrace.seed, Zero<ASizeT>())
        );
        reflectedRaytrace.within(incidentRaytrace);
        reflectedRaytrace.importance = reflectionImportance;
        // a rough surface gets area lights by its highlight, also without glossy samples; a regularized path stays
        // glossy after a glossy reflection
        reflectedRaytrace.glossy = rough || (cache.configuration.regularizePaths && incidentRaytrace.glossy);
        reflectedRaytrace.diffuseBounce = incidentRaytrace.diffuseBounce;
        reflectedRaytrace.heatBounce = incidentRaytrace.heatBounce;
        reflectedRaytrace.causticPath = incidentRaytrace.causticPath && !rough;
        reflectedRaytrace.features = features;
        reflectedRaytrace.lanes = incidentRaytrace.lanes;
        reflectedRaytrace.cone = reflectedCone(incidentRaytrace, brdf);
        if (hasWidth(incidentRaytrace.rayCast))
        {
            takeWidth(reflectedRaytrace);
        }
        const auto reflectedHit = trace(reflectedRaytrace, cache);

        brdf.lighting.reflected = reflectedHit.color * brdf.reflectanceCoefficient;

        cache.statistics.secondaryRays += One<ASizeT>();
        cache.statistics.missedSecondaryRays +=
            static_cast<ASizeT>(outOfReach(reflectedRaytrace.rayCast, x(reflectedHit.depth)));
    }

    // Averages reflection rays in directions of microfacet normals drawn from the GGX distribution of visible normals
    // (Heitz 2018), each weighted by the BRDF times the cosine per its density, G2 / G1(V) (height-correlated, as the
    // highlights take it), its microfacet's Fresnel reflectance (the specular lobe's) and the compensation of the
    // multiple scattering between the microfacets. Directions below the surface count as black. With shadow rays to
    // area lights, a ray that finds a light's emitter adds the light to the highlight instead, weighed against the
    // light's shadow rays (multiple importance sampling, SceneShader::sampleLighting). At a dielectric interface, the
    // microfacets' Fresnel reflectance (1 for a microfacet that reflects totally, Walter et al. 2007) holds only where
    // the refraction samples microfacets too (microfacetEta); with a mirror refraction, both lobes take the smooth
    // surface's, so that they keep the energy.
    void Raytracer::traceGlossyReflection(
        const Raytrace& incidentRaytrace, const Float maxDistance, const Float reflectionVisibilityIndex,
        const Float reflectionImportance, const Float roughness, const Float4* const microfacetEta,
        RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& intersection = brdf.intersection;
        // the normals on the side the ray comes from, which isn't the outside for a ray inside a transmissive object
        // (smoothedNdotI is the same in every lane)
        const auto facesViewer = intersection.smoothedNdotI < Zero<Float4>();
        const auto N = select(facesViewer, intersection.smoothedNormal, -intersection.smoothedNormal);
        const auto geometricNormal = select(facesViewer, intersection.surfaceNormal, -intersection.surfaceNormal);
        const auto V = -incidentRaytrace.rayCast.ray.direction;

        const auto samples =
            glossyReflectionSamples(cache.configuration.glossySamples, reflectionVisibilityIndex, roughness);
        const auto sampleVisibilityIndex = reflectionVisibilityIndex / static_cast<Float>(samples);
        // the shadow rays of the area lights at this hit, against which the rays weigh the emitters they find
        const auto weighsEmitters = cache.configuration.areaLightRays > Zero<ASizeT>();
        const auto lightSamples =
            SceneShader::areaLightSamples(cache.configuration.areaLightRays, incidentRaytrace.visibilityIndex);
        const auto lightCutoff =
            SceneShader::adaptedVisibilityCutoff(cache.configuration.visibilityCutoff, incidentRaytrace.importance);
        const auto perMicrofacet = !brdf.fresnel.isDielectric() || microfacetEta;
        // the VNDF samples' weight, the BRDF times the cosine per their density: F G2 / G1(V), with the multiple
        // scattering between the microfacets compensated
        const auto lobe = GGXReflectionLobe(N, V, roughness);
        const auto compensation =
            brdf.fresnel.multipleScattering(max(lobe.viewCosine(), Zero<Float>()), roughness);

        // the shift of the sample sequence once per hit, and the reflected rays' seeds (reflectionSeed) 8 at a time,
        // all hashed in SIMD lanes
        const auto sequenceOffset = sequenceOffset2D(incidentRaytrace.strataSeed);
        UInt8_32 reflectionSeeds;
        // the samples 8 at a time too: their microfacet normals, directions, cosines (to the normal and the geometric
        // normal), the angular part of their microfacets' Fresnel reflectance and their masking in SIMD lanes; the
        // rays one by one
        Float3x8 directions;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 maskings;
        // the lanes whose directions go below the surface, as bits
        auto below = Zero<Int_32>();
        // and their densities, for the emitters they find. A lobe that doesn't reflect (F0 = 0, equal indices)
        // reflects no light of them, as sampleLighting has it.
        Float8 densities;
        const auto reflectsEmitters = weighsEmitters && brdf.fresnel.reflects();
        // The background a ray finds, straight or through transmissive surfaces, is shared with an environment
        // light's shadow rays at this hit, which take its highlight where the lobe reflects and the hit is seen from
        // outside (sampleEnvironmentLight)
        const auto seenFromOutside = x(intersection.smoothedNdotI) < Zero<Float>();
        auto lightShare = LightShare(
            *cache.configuration.sceneShader, intersection.vertex, N,
            reflectsEmitters && seenFromOutside ? cache.configuration.areaLightRays : Zero<ASizeT>(), samples
        );

        // a ray stands for its share of the lobe, besides the mirror's cone
        const auto mirrorCone = reflectedCone(incidentRaytrace, brdf);

        // the light whose emitter the rays found last, as this hit sees it: most rays of a hit find the same one
        std::optional<SceneShader::LightPointSampler> emitterSampler;
        // and an emitter found through transmissive surfaces with the area lights' shadow rays, as one found straight
        if (reflectsEmitters)
        {
            lightShare.weighEmitters(incidentRaytrace, intersection, lightCutoff, lightSamples, emitterSampler);
        }

        auto reflected = spectral::Spectrum::zero();
        auto highlight = Zero<spectral::SpectralVector>();
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % UInt8_32::SIZE;
            if (lane == Zero<ASizeT>())
            {
                const auto firstValue = static_cast<UInt_32>(sample) + One<UInt_32>();
                reflectionSeeds = deriveSeeds(incidentRaytrace.seed, firstValue);

                Float8 xiX, xiY;
                sequencePoints2D(
                    sequenceOffset, stratifiedIndex(incidentRaytrace.stratum, samples, sample), xiX, xiY
                );
                const auto lobeSamples = lobe.sample(xiX, xiY);
                directions = lobeSamples.directions;
                below = static_cast<Int_32>(isNegative(
                    (dot(lobeSamples.directions, convert<Float3>(N)) <= Zero<Float8>())
                    | (dot(lobeSamples.directions, convert<Float3>(geometricNormal)) <= Zero<Float8>())
                ));
                fresnelTerms = brdf.fresnel.angularTerms(lobeSamples.fresnelCosines);
                maskings = lobeSamples.weights;
                densities = lobeSamples.densities;
            }
            if ((below & (One<Int_32>() << lane)) != Zero<Int_32>())
            {
                continue;
            }
            const auto direction = convert<Float4>(aos(directions, lane));

            const auto reflectedRayCast = RayCast(
                Ray(intersection.vertex, direction), incidentRaytrace.rayCast.cullingMask,
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                maxDistance
            );
            auto reflectedRaytrace = Raytrace(
                reflectedRayCast, &intersection, incidentRaytrace.traceDepth + One<ASizeT>(), sampleVisibilityIndex,
                incidentRaytrace.spectralContext, reflectionSeeds[lane]
            );
            reflectedRaytrace.within(incidentRaytrace);
            // each ray estimates the whole reflection: the cutoffs see the reflection's importance, not its share
            reflectedRaytrace.importance = reflectionImportance;
            reflectedRaytrace.glossy = true;
            // (inside glass the way goes on as the photons' does)
            reflectedRaytrace.causticPath = incidentRaytrace.causticPath && !anyTrue(facesViewer);
            reflectedRaytrace.diffuseBounce = incidentRaytrace.diffuseBounce;
            reflectedRaytrace.heatBounce = incidentRaytrace.heatBounce;
            reflectedRaytrace.weighsEmitters = weighsEmitters;
            reflectedRaytrace.lanes = incidentRaytrace.lanes;
            lightShare.direction = direction;
            lightShare.rayDensity = densities[lane];
            reflectedRaytrace.lightShare = &lightShare;
            reflectedRaytrace.cone = mirrorCone.withLobeShare(samples, densities[lane]);
            const auto reflectedHit = trace(reflectedRaytrace, cache);

            cache.statistics.secondaryRays += One<ASizeT>();
            cache.statistics.missedSecondaryRays +=
                static_cast<ASizeT>(outOfReach(reflectedRaytrace.rayCast, x(reflectedHit.depth)));

            if (reflectedHit.emitterLight)
            {
                // the light's own estimate, weighed, needs no clamp
                if (reflectsEmitters)
                {
                    if (!emitterSampler || emitterSampler->light != reflectedHit.emitterLight)
                    {
                        emitterSampler.emplace(cache.configuration.sceneShader->lightPointSampler(
                            *reflectedHit.emitterLight, incidentRaytrace, lightCutoff, intersection
                        ));
                    }
                    auto emitterHighlight = weighedEmitterHighlight(
                        *emitterSampler, direction * x(reflectedHit.depth),
                        brdf.fresnel.reflectanceOf(fresnelTerms[lane]) * compensation, maskings[lane],
                        densities[lane], samples, lightSamples
                    );
                    // through the fog as the shadow rays' part comes
                    if (const auto* const fog = cache.configuration.sceneShader->getFog())
                    {
                        emitterHighlight *= spectral::SpectralVector(
                            fog->transmittance(reflectedRaytrace.rayCast.ray, x(reflectedHit.depth))
                        );
                    }
                    highlight += emitterHighlight;
                }
                // what the fog and the air on the way there scatter is the ray's as any other's
                if (!anyTrue(reflectedHit.color.data > Zero<spectral::SpectralVector>()))
                {
                    continue;
                }
            }
            // the clamp against fireflies scales the whole spectrum, so that the colour stays
            const auto fresnel = perMicrofacet
                                     ? brdf.fresnel.reflectanceOf(fresnelTerms[lane])
                                     : brdf.reflectanceCoefficient;
            reflected += spectral::limitPeak(
                             reflectedHit.color, incidentRaytrace.spectralContext->clampWeights,
                             cache.configuration.glossyClamp
                         )
                * (fresnel * compensation * spectral::SpectralVector(maskings[lane]));
        }
        const auto perSample = One<Float>() / static_cast<Float>(samples);
        brdf.lighting.reflected = reflected * perSample;
        if (weighsEmitters)
        {
            brdf.lighting.specular += spectral::Spectrum{highlight * spectral::SpectralVector(perSample)};
        }
    }

    // Subsurface scattering by a reflectance profile (a BSSRDF as the product of the Fresnel transmittances at both
    // ends and a profile of the distance between them, brdf::BurleyProfile): the light that enters the object around
    // the hit leaves at the hit, so the hit's diffuse light is the mean of that at entry points, each weighed by its
    // profile per the density it was picked with, per wavelength, over the sum of these weights (a ratio estimator: the
    // profile's share of the surface that is there. A profile's integral over a plane is 1, but over a small or thin
    // object or next to an edge much of it finds no surface; that light isn't lost in the object, it leaves through the
    // surface there is. And an evenly lit surface has no noise.) The points come from probe rays (King et al. 2013,
    // "BSSRDF Importance Sampling"): from a disk around the hit, sampled by the mean of the wavelengths' profiles (its
    // quantiles: each wavelength's profile per the mean is a smooth weight, so the wavelengths share the points without
    // colour noise), along the shading normal (half of them) or one of two tangents (a quarter each, for the surface
    // that the normal sees edge-on), through the sphere of the profiles' reach, against the hit's object only. Each
    // of a ray's crossings is an entry point. The axes weigh each other by multiple importance sampling (the balance
    // heuristic): a point's density is the sum over the axes of the mean profile at its distance from the axis, times
    // the cosine of its normal to the axis. The samples come in fours, each with every axis's share, so that a flat
    // surface gets every second one and no noise from the choice; each axis has a sample sequence of its own (its
    // samples' radii and angles spread evenly, whatever the other axes take). An entry point takes the lights' diffuse
    // light as a hit seen along its normal does (SceneShader::sampleLighting: what the specular lobe leaves at each
    // light's direction, the Fresnel transmittance into the surface; the lobe's at the hit towards the viewer is the
    // diffuse coupling). The indirect light (the ambient light, the diffuse rays, the irradiance records) stays the
    // hit's own. A profile assumes a flat, semi-infinite medium: thin parts and edges are off (the far side of a thin
    // part counts by its distance alone), and no light passes to the far side beyond the reach. Not at the hits of
    // diffuse rays, where the surface adds less than one sample would or is seen from inside: there it reflects as
    // Lambert's, the same light without the spread.
    void Raytracer::traceSubsurface(
        const Raytrace& incidentRaytrace, const ASizeT diffuseRays, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& configuration = cache.configuration;
        const auto& intersection = brdf.intersection;
        const auto diffuseWeight = visibleMaxOf(incidentRaytrace, brdf.surface.diffusion.data);
        const auto diffuseVisibilityIndex = incidentRaytrace.visibilityIndex * diffuseWeight;
        const auto diffuseImportance = incidentRaytrace.importance * diffuseWeight;
        const auto maxSamples = static_cast<Float>(configuration.subsurfaceSamples);
        if (configuration.subsurfaceSamples == Zero<ASizeT>() || incidentRaytrace.diffuseBounce
            || !(maxSamples * diffuseVisibilityIndex >= One<Float>())
            || belowCutoff(diffuseImportance, configuration.visibilityCutoff)
            || !(spectral::spectralMax(brdf.surface.subsurface) > Zero<Float>())
            || dot3(intersection.surfaceNormal, incidentRaytrace.rayCast.ray.direction) > Zero<Float>())
        {
            return;
        }
        const auto profile = brdf::BurleyProfile(brdf.surface.diffusion.data, brdf.surface.subsurface.data);
        if (!profile.scatters())
        {
            return;
        }

        // in fours: every axis its share
        constexpr ASizeT AxesCycle = 4;
        const auto wanted = static_cast<ASizeT>(
            clamp(vectorization::ceil(maxSamples * diffuseVisibilityIndex), One<Float>(), maxSamples)
        );
        const auto samples = (wanted + AxesCycle - One<ASizeT>()) / AxesCycle * AxesCycle;
        const auto sampleVisibilityIndex = diffuseVisibilityIndex / static_cast<Float>(samples);
        const auto entryCutoff =
            SceneShader::adaptedVisibilityCutoff(configuration.visibilityCutoff, diffuseImportance);

        // the frame around the shading normal: its rows are the axes, the normal last
        const auto N = intersection.smoothedNormal;
        const auto frame = tangentFrame(N);
        const Float4 axes[] = {frame.row0, frame.row1, frame.row2};
        // the samples' axes, the same in every block of 8: a row of the frame, and its share of the samples
        alignas(YMM_ALIGNMENT) static constexpr Float AxisRows[Float8::SIZE] = {2, 2, 0, 1, 2, 2, 0, 1};
        const auto axisRows = Float8(AxisRows);
        const auto alongNormal = axisRows == Float8(static_cast<Float>(2));
        const auto alongFirst = axisRows == Zero<Float8>();
        const auto axisShares = Float4(
            static_cast<Float>(0.25), static_cast<Float>(0.25), Half<Float>(), Zero<Float>()
        );

        const auto reach = profile.reach();
        // the axes' sequences: the normal's points for two of four samples, a tangent's for one
        const auto normalOffset = sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, SubsurfaceSequenceSeed));
        const auto firstOffset =
            sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, SubsurfaceSequenceSeed + One<UInt_32>()));
        const auto secondOffset =
            sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, SubsurfaceSequenceSeed + Two<UInt_32>()));
        const auto normalSamples = samples / Two<ASizeT>();
        const auto tangentSamples = samples / AxesCycle;
        const auto probeCulling = cullingOrientationToMask(Zero<Int>());
        const auto* const group = scatteringGroupOf(intersection);
        const auto mediumMaterial = mediumMaterialAt(intersection);

        // the probe rays 8 at a time in SIMD lanes: their origins on the sphere of the profile's reach, relative to
        // the hit, their directions and lengths; the rays and the entry points' light one by one
        UInt8_32 seeds;
        Float3 origins[Float3x8::SIZE_SOA];
        Float3x8 directions;
        Float8 lengths;

        auto gathered = Zero<spectral::SpectralVector>();
        auto weights = Zero<spectral::SpectralVector>();
        EntryRecords records;
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % Float8::SIZE;
            if (lane == Zero<ASizeT>())
            {
                seeds = deriveSeeds(incidentRaytrace.seed, SubsurfaceSeeds + static_cast<UInt_32>(sample));
                // the next points of each axis's sequence, moved to the lanes of the axis's samples
                Float8 normalX, normalY, firstX, firstY, secondX, secondY;
                sequencePoints2D(
                    normalOffset,
                    stratifiedIndex(incidentRaytrace.stratum, normalSamples, sample / Two<ASizeT>()), normalX, normalY
                );
                const auto tangentIndex =
                    stratifiedIndex(incidentRaytrace.stratum, tangentSamples, sample / AxesCycle);
                sequencePoints2D(firstOffset, tangentIndex, firstX, firstY);
                sequencePoints2D(secondOffset, tangentIndex, secondX, secondY);
                // by AxisRows: the normal's first four points in the lanes 0, 1, 4 and 5, each tangent's first two in
                // the lanes 2 and 6, 3 and 7
                const auto inAxisLanes = [](const Float8& normal, const Float8& first, const Float8& second) noexcept
                {
                    const auto ofNormal = lowerHalf(normal);
                    // (first 0, first 1, second 0, second 1)
                    const auto ofTangents = xy_xy(lowerHalf(first), lowerHalf(second));
                    return Float8(
                        swizzledBlend2x2<0, 1, 0, 2>(ofNormal, ofTangents),
                        swizzledBlend2x2<2, 3, 1, 3>(ofNormal, ofTangents)
                    );
                };
                const auto xiX = inAxisLanes(normalX, firstX, secondX);
                const auto xiY = inAxisLanes(normalY, firstY, secondY);
                const auto radii = profile.sampleRadii(xiX);
                Float8 sinPhi, cosPhi;
                sincos(xiY * (Two<Float8>() * Pi<Float8>()), sinPhi, cosPhi);
                const auto a = radii * cosPhi;
                const auto b = radii * sinPhi;
                // half the chord of the sphere of the profiles' reach
                const auto height = sqrt(max(negativeMultiplyAdd(radii, radii, Float8(reach * reach)), Zero<Float8>()));
                // in the frame: the disk across the sample's axis, the height along it
                const auto one = One<Float8>();
                const auto zero = Zero<Float8>();
                const auto local = Float3x8(
                    select(alongNormal, a, select(alongFirst, height, b)),
                    select(alongNormal, b, select(alongFirst, a, height)),
                    select(alongNormal, height, select(alongFirst, b, a))
                );
                const auto localAxes = Float3x8(
                    select(alongNormal, zero, select(alongFirst, one, zero)),
                    select(alongNormal, zero, select(alongFirst, zero, one)), select(alongNormal, one, zero)
                );
                store(local * frame, origins);
                directions = localAxes * frame * NegativeOne<Float8>();
                lengths = height + height;
            }

            // the probe ray's crossings with the object: each is an entry point (picking one of them would add its
            // noise where one side is lit much brighter, a thin part with a lamp behind it)
            const auto direction = convert<Float4>(aos(directions, lane));
            auto remaining = lengths[lane];
            auto probe = RayCast(
                Ray(intersection.vertex + convert<Float4>(origins[lane]), direction), probeCulling, Zero<Size2>(),
                remaining
            );
            SceneIntersection entries[MaxProbeCrossings];
            SceneIntersection crossing;
            SceneIntersection previous;
            const SceneIntersection* from = nullptr;
            auto crossings = Zero<ASizeT>();
            auto crossed = Zero<ASizeT>();
            while (crossed < MaxProbeCrossings && remaining > Zero<Float>())
            {
                auto within = false;
                const auto distance =
                    mediumCrossing(*intersection.object, mediumMaterial, group, probe, from, crossing, within);
                if (outOfReach(probe, distance))
                {
                    break;
                }
                ++crossed;
                // a crossing inside another object of the medium is no surface
                if (const auto interior = within
                        || (group
                            && insideAnother(
                                *group, crossing.object,
                                multiplyAdd(
                                    crossing.surfaceNormal, Float4(mediumNudge(crossing.vertex)), crossing.vertex
                                ),
                                crossing.surfaceNormal
                            ));
                    !interior)
                {
                    entries[crossings++] = crossing;
                }
                remaining -= distance;
                previous = crossing;
                from = &previous;
                probe = RayCast(
                    Ray(crossing.vertex, direction), probeCulling,
                    Size2(reinterpret_cast<ASizeT>(crossing.object), reinterpret_cast<ASizeT>(crossing.node)),
                    remaining
                );
            }
            for (auto index = Zero<ASizeT>(); index < crossings; ++index)
            {
                auto& entry = entries[index];
                // the density of the entry point over the surface: per axis the mean profile at its distance from
                // the axis, times the cosine of its normal to the axis, as a probe ray along the axis meets the
                // surface
                const auto toEntry = entry.vertex - intersection.vertex;
                const auto distance = length3(toEntry);
                auto density = Zero<Float>();
                for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
                {
                    const auto along = dot3(toEntry, axes[axis]);
                    const auto across =
                        vectorization::sqrt(max(distance * distance - along * along, Zero<Float>()));
                    density += axisShares[axis] * vectorization::abs(dot3(entry.surfaceNormal, axes[axis]))
                        * profile.density(across);
                }
                if (!(density > Zero<Float>()))
                {
                    continue;
                }
                const auto weight = profile.evaluate(distance) * spectral::SpectralVector(reciprocal(density));
                weights += weight;
                bendEntry(entry);

                // the lights at the entry point, seen along its normal from outside; a ray's crossings each with
                // samples of their own
                const auto entrySample = sample + index * samples;
                if (const auto coverage = addEntryRecords(entry, weight, incidentRaytrace, cache, records);
                    diffuseRays > Zero<ASizeT>() && coverage < One<Float>())
                {
                    addEntryRay(
                        gatherEntryIrradiance(
                            entry, incidentRaytrace, brdf, sampleVisibilityIndex, diffuseImportance, entrySample,
                            cache
                        ),
                        weight, coverage, records
                    );
                }
                gathered += entryIrradiance(
                    entry, incidentRaytrace, sampleVisibilityIndex, diffuseImportance, entryCutoff,
                    deriveSeed(seeds[lane], static_cast<UInt_32>(index)),
                    deriveSeed(
                        incidentRaytrace.strataSeed, SubsurfaceEntrySequenceSeeds + static_cast<UInt_32>(entrySample)
                    ),
                    diffuseRays, cache, brdf
                ) * weight;
            }
        }
        applyEntryRecords(records, weights, brdf);
        // a wavelength whose profile found no surface keeps the hit's own light
        const auto found = weights > Zero<spectral::SpectralVector>();
        brdf.lighting.diffuse = spectral::Spectrum{
            select(
                found, gathered / select(found, weights, One<spectral::SpectralVector>()), brdf.lighting.diffuse.data
            )
        };
    }

    // Subsurface scattering by a random walk through the object (the volumetric path tracing of Blender's Cycles and
    // Arnold; Wrenninge et al. 2017): the light that leaves at the hit is followed back into the object, in a direction
    // of Lambert's distribution below the surface, along distances sampled by the medium's extinction and turns by
    // Henyey and Greenstein's phase function (shading::RandomWalkMedium, HenyeyGreensteinLobe), until it crosses the
    // surface again: there it entered, as the lights' diffuse light of a hit seen along its normal
    // (entryIrradiance), weighed by the walk's throughput per wavelength. The wavelengths share a walk: each step's
    // distance comes by one wavelength's extinction, picked by the throughput, the others weighed against it. All
    // orders of scattering are in it, the single scattering too, and any shape: thin parts let light through, edges
    // glow, and the far side of an object gets its light (a BSSTDF as well as a BSSRDF). The surface's diffusion is the
    // albedo of all it reflects (the medium's single-scattering albedo follows from it). As with the profile, the
    // hit's light is the sum of the walks' light, each weighed by its throughput, over the sum of the throughputs (a
    // ratio estimator): an evenly lit object reflects its albedo without noise, whatever its shape, and the walks
    // given up within their bounces (a few percent of a nearly white medium) take no light away. What a thin part
    // lets through it doesn't reflect: the two share the albedo. The crossings are the hit's object's or, in a scattering group,
    // those of all its objects: a walk leaves one of them into another where they touch or overlap. The indirect light
    // stays the hit's own, but for the walks' ends that irradiance records cover. As the profile, not at the hits of
    // diffuse rays, where the surface adds less than one walk would or is seen from inside.
    void Raytracer::traceSubsurfaceWalk(
        const Raytrace& incidentRaytrace, const ASizeT diffuseRays, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& configuration = cache.configuration;
        const auto& intersection = brdf.intersection;
        const auto diffuseWeight = visibleMaxOf(incidentRaytrace, brdf.surface.diffusion.data);
        const auto diffuseVisibilityIndex = incidentRaytrace.visibilityIndex * diffuseWeight;
        const auto diffuseImportance = incidentRaytrace.importance * diffuseWeight;
        const auto maxSamples = static_cast<Float>(configuration.subsurfaceSamples);
        if (configuration.subsurfaceSamples == Zero<ASizeT>() || incidentRaytrace.diffuseBounce
            || !(maxSamples * diffuseVisibilityIndex >= One<Float>())
            || belowCutoff(diffuseImportance, configuration.visibilityCutoff)
            || !(spectral::spectralMax(brdf.surface.subsurface) > Zero<Float>())
            || dot3(intersection.surfaceNormal, incidentRaytrace.rayCast.ray.direction) > Zero<Float>())
        {
            return;
        }
        const auto medium = RandomWalkMedium(
            brdf.surface.diffusion.data, brdf.surface.subsurface.data, brdf.surface.subsurfaceAnisotropy
        );
        if (!medium.scatters())
        {
            return;
        }
        const auto similar = medium.reduced();
        const auto guide = DwivediGuide(similar);

        const auto samples = static_cast<ASizeT>(
            clamp(vectorization::ceil(maxSamples * diffuseVisibilityIndex), One<Float>(), maxSamples)
        );
        const auto sampleVisibilityIndex = diffuseVisibilityIndex / static_cast<Float>(samples);
        const auto exitCutoff =
            SceneShader::adaptedVisibilityCutoff(configuration.visibilityCutoff, diffuseImportance);

        const auto* const group = scatteringGroupOf(intersection);
        const auto mediumMaterial = mediumMaterialAt(intersection);
        const auto culling = cullingOrientationToMask(Zero<Int>());
        const auto hitIds =
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node));
        SceneIntersection crossing;
        // the medium's bounds: a walk that slips through its surface (a crossing lost to rounding at an edge) would
        // go on outside for as long as the roulette lets it
        auto bounds = AxisAlignedBoundingBox{};
        if (group)
        {
            for (const auto& member : *group)
            {
                bounds = static_cast<const GeometryNode&>(*member.object).includeInBounding(bounds);
            }
        }
        else
        {
            bounds = static_cast<const GeometryNode&>(*intersection.object).includeInBounding(bounds);
        }
        // the walks guided to the far side: where the object's thickness below the hit lets light through
        auto walks = samples;
        auto farWalks = Zero<ASizeT>();
        if (const auto decay = guide.slowestDecay(); decay < std::numeric_limits<Float>::infinity())
        {
            const auto reach = FarWalkDepth / decay;
            const auto probe = RayCast(Ray(intersection.vertex, -intersection.smoothedNormal), culling, hitIds, reach);
            auto within = false;
            if (!outOfReach(
                    probe,
                    mediumCrossing(*intersection.object, mediumMaterial, group, probe, &intersection, crossing, within)
                ))
            {
                walks = samples + samples / Two<ASizeT>();
                farWalks = walks - (walks + FarWalkCycle - One<ASizeT>()) / FarWalkCycle;
            }
        }
        const auto farShare = static_cast<Float>(farWalks) / static_cast<Float>(walks);
        // the walks' first directions 8 at a time in SIMD lanes; their steps one by one
        const auto entries = LambertLobe(-intersection.smoothedNormal);
        const auto sequenceOffset = sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, WalkSequenceSeed));
        UInt8_32 seeds;
        Float3x8 directions;

        auto gathered = Zero<spectral::SpectralVector>();
        auto weights = Zero<spectral::SpectralVector>();
        EntryRecords records;
        for (auto sample = Zero<ASizeT>(); sample < walks; ++sample)
        {
            const auto lane = sample % Float8::SIZE;
            if (lane == Zero<ASizeT>())
            {
                seeds = deriveSeeds(incidentRaytrace.seed, WalkSeeds + static_cast<UInt_32>(sample));
                Float8 xiX, xiY;
                sequencePoints2D(
                    sequenceOffset, stratifiedIndex(incidentRaytrace.stratum, walks, sample), xiX, xiY
                );
                directions = entries.sample(xiX, xiY).directions;
            }
            // a direction that the geometric normal doesn't let into the object
            if (!(dot3(convert<Float4>(aos(directions, lane)), intersection.surfaceNormal) < Zero<Float>()))
            {
                continue;
            }

            // the first walk of each cycle goes back to the near side
            const auto intoDepth = farWalks > Zero<ASizeT>() && sample % FarWalkCycle != Zero<ASizeT>();
            auto walk = RandomWalk(
                medium, similar, guide, intersection.smoothedNormal, convert<Float4>(aos(directions, lane)),
                intoDepth ? RandomWalk::Kind::Far : RandomWalk::Kind::Near, farShare, seeds[lane]
            );
            auto position = intersection.vertex;
            auto originIds = hitIds;
            const SceneIntersection* from = &intersection;
            auto left = false;
            Float4 direction;
            Float distance;
            while (walk.step(direction, distance))
            {
                const auto probe = RayCast(Ray(position, direction), culling, originIds, distance);
                auto within = false;
                if (const auto crossed =
                        mediumCrossing(*intersection.object, mediumMaterial, group, probe, from, crossing, within);
                    !outOfReach(probe, crossed))
                {
                    // where a part of another material begins inside the object, the walk ends without light
                    if (within)
                    {
                        break;
                    }
                    walk.cross(crossed);
                    // out of the object crossed, unless into another one of the medium
                    if (dot3(direction, crossing.surfaceNormal) > Zero<Float>()
                        && !(group
                            && insideAnother(
                                *group, crossing.object,
                                multiplyAdd(direction, Float4(mediumNudge(crossing.vertex)), crossing.vertex),
                                direction
                            )))
                    {
                        left = true;
                        break;
                    }
                    // on from just behind the surface, not from it: where two pieces' faces coincide, the walk would
                    // cross the one and the other in turn without getting anywhere, each leaving out only its own
                    position = multiplyAdd(direction, Float4(mediumNudge(crossing.vertex)), crossing.vertex);
                    originIds = Zero<Size2>();
                    from = nullptr;
                }
                else
                {
                    walk.scatter();
                    position = multiplyAdd(direction, Float4(distance), position);
                    if (anyTrue3(position < bounds.minimum) || anyTrue3(position > bounds.maximum))
                    {
                        break;
                    }
                    originIds = Zero<Size2>();
                    from = nullptr;
                }
            }
            if (!left)
            {
                continue;
            }
            const auto throughput = walk.throughput();

            // where the walk leaves, its light enters
            weights += throughput;
            bendEntry(crossing);
            if (const auto coverage = addEntryRecords(crossing, throughput, incidentRaytrace, cache, records);
                diffuseRays > Zero<ASizeT>() && coverage < One<Float>())
            {
                addEntryRay(
                    gatherEntryIrradiance(
                        crossing, incidentRaytrace, brdf, sampleVisibilityIndex, diffuseImportance, sample, cache
                    ),
                    throughput, coverage, records
                );
            }
            gathered += entryIrradiance(
                crossing, incidentRaytrace, sampleVisibilityIndex, diffuseImportance, exitCutoff, seeds[lane],
                deriveSeed(incidentRaytrace.strataSeed, WalkExitSequenceSeeds + static_cast<UInt_32>(sample)),
                diffuseRays, cache, brdf
            ) * throughput;
        }
        applyEntryRecords(records, weights, brdf);
        // a wavelength none of whose walks left keeps the hit's own light
        const auto found = weights > Zero<spectral::SpectralVector>();
        brdf.lighting.diffuse = spectral::Spectrum{
            select(
                found, gathered / select(found, weights, One<spectral::SpectralVector>()), brdf.lighting.diffuse.data
            )
        };
    }

    // The indirect light at a point where light enters a scattering medium and no irradiance record covers it: one
    // diffuse ray from there (the entry points of a hit are many: together they gather as the hit's own rays would)
    spectral::Spectrum Raytracer::gatherEntryIrradiance(
        const SceneIntersection& entry, const Raytrace& incidentRaytrace, const BRDFParameters& brdf,
        const Float visibilityIndex, const Float importance, const ASizeT sample, RaytracerCache& cache
    )
    {
        const auto lobe = LambertLobe(entry.smoothedNormal);
        return gatherIrradiance(
            lobe, entry, entry.surfaceNormal, incidentRaytrace, incidentRaytrace.rayCast.maxDistance - brdf.viewDistance,
            One<ASizeT>(), visibilityIndex, importance, EntryRaySeeds + static_cast<UInt_32>(sample),
            EntrySequenceSeeds + static_cast<UInt_32>(sample), cache
        );
    }

    // Traces rays in the lobe's directions from a surface point and gives the irradiance they bring: pi times their
    // mean radiance for Lambert's lobe, whose samples weigh 1 (traceDiffuseReflection's rays, for another point and
    // side than the hit's: any lobe sampled by the cosine). A direction that the geometric normal doesn't let out
    // counts as black; a ray that leaves the scene brings the background, shared with an environment light's shadow
    // rays by its density.
    spectral::Spectrum Raytracer::gatherIrradiance(
        const Lobe& lobe, const SceneIntersection& origin, const Float4& geometricNormal,
        const Raytrace& incidentRaytrace, const Float maxDistance, const ASizeT samples,
        const Float visibilityIndex, const Float importance, const UInt_32 raySeeds, const UInt_32 sequenceSeed,
        RaytracerCache& cache
    )
    {
        const auto& configuration = cache.configuration;
        const auto sampleVisibilityIndex = visibilityIndex / static_cast<Float>(samples);
        const auto sequenceOffset = sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, sequenceSeed));
        UInt8_32 seeds;
        Float3x8 directions;
        Float8 rayWeights;
        Float8 densities;
        // the lanes whose directions go below the surface, as bits
        auto below = Zero<Int_32>();
        // from a point elsewhere than the hit: its rays spread by their shares of the lobe
        const auto cone = RayCone(Zero<Float>(), incidentRaytrace.cone.angle());
        // the background a ray finds is shared with an environment light's shadow rays at the origin
        auto lightShare = LightShare(
            *configuration.sceneShader, origin.vertex, origin.smoothedNormal, configuration.areaLightRays,
            configuration.diffuseSamples
        );

        auto gathered = spectral::Spectrum::zero();
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % UInt8_32::SIZE;
            if (lane == Zero<ASizeT>())
            {
                seeds = deriveSeeds(incidentRaytrace.seed, raySeeds + static_cast<UInt_32>(sample));
                Float8 xiX, xiY;
                sequencePoints2D(
                    sequenceOffset, stratifiedIndex(incidentRaytrace.stratum, samples, sample), xiX, xiY
                );
                const auto lobeSamples = lobe.sample(xiX, xiY);
                directions = lobeSamples.directions;
                below = static_cast<Int_32>(isNegative(
                    dot(lobeSamples.directions, convert<Float3>(geometricNormal)) <= Zero<Float8>()
                ));
                rayWeights = lobeSamples.weights;
                densities = lobeSamples.densities;
            }
            if ((below & (One<Int_32>() << lane)) != Zero<Int_32>())
            {
                continue;
            }
            const auto direction = convert<Float4>(aos(directions, lane));
            auto raytrace = Raytrace(
                RayCast(
                    Ray(origin.vertex, direction), incidentRaytrace.rayCast.cullingMask,
                    Size2(reinterpret_cast<ASizeT>(origin.object), reinterpret_cast<ASizeT>(origin.node)), maxDistance
                ),
                &origin, incidentRaytrace.traceDepth + One<ASizeT>(), sampleVisibilityIndex,
                incidentRaytrace.spectralContext, seeds[lane]
            );
            raytrace.within(incidentRaytrace);
            raytrace.importance = importance;
            raytrace.glossy = true;
            raytrace.diffuseBounce = true;
            // (a diffuse ray's own hit has none behind it; traceHeatBounce's rays come from a path's hit)
            raytrace.heatBounce = incidentRaytrace.diffuseBounce ? incidentRaytrace.heatBounce + One<UInt_32>()
                                                                 : Zero<UInt_32>();
            raytrace.causticPath = true;
            lightShare.direction = direction;
            lightShare.rayDensity = densities[lane];
            raytrace.lightShare = &lightShare;
            raytrace.cone = cone.withLobeShare(samples, densities[lane]);
            const auto hit = trace(raytrace, cache);

            cache.statistics.secondaryRays += One<ASizeT>();
            const auto missed = outOfReach(raytrace.rayCast, x(hit.depth));
            cache.statistics.missedSecondaryRays += static_cast<ASizeT>(missed);

            const auto weight = rayWeights[lane];
            gathered += spectral::limitPeak(
                            hit.color, incidentRaytrace.spectralContext->clampWeights, configuration.glossyClamp
                        )
                * weight;
        }
        return gathered * (Pi<Float>() / static_cast<Float>(samples));
    }

    // Thin translucency (a diffuse transmission lobe: Lambert's on the far side): the light that a thin surface
    // sends through to the viewer's side, for leaves, paper and lampshades. The far side is the surface's other side,
    // or for a thin solid (a slab, a mesh with thickness) the point where a ray along the normal leaves it: its lights
    // as a hit seen along its normal gets them, and where the hit gathers indirect light, diffuse rays into the far
    // hemisphere (irradiance records where they cover the point). applyBRDF takes the surface's translucency of this
    // irradiance in place of the near side's. No scattering distance: the light leaves where it entered, straight
    // across.
    void Raytracer::traceTranslucency(
        const Raytrace& incidentRaytrace, const Float maxDistance, const ASizeT diffuseRays, RaytracerCache& cache,
        BRDFParameters& brdf
    )
    {
        const auto& configuration = cache.configuration;
        const auto& intersection = brdf.intersection;
        const auto weight =
            visibleMaxOf(incidentRaytrace, brdf.surface.diffusion.data * brdf.surface.translucency.data);
        if (!(weight > Zero<Float>()))
        {
            return;
        }
        const auto visibilityIndex = incidentRaytrace.visibilityIndex * weight;
        const auto importance = incidentRaytrace.importance * weight;
        if (belowCutoff(importance, configuration.visibilityCutoff))
        {
            return;
        }

        // the far side: where a ray along the normal, away from the viewer, leaves the object, or the hit's own back
        SceneIntersection farSide;
        // (however far away it is: a translucent object counts as thin)
        static_cast<void>(farSideOf(intersection, farSide));
        const auto farNormal = farSide.smoothedNormal;
        const auto farGeometricNormal = farSide.surfaceNormal;

        // (heat has no lights: a sheet's far side sends on what its surroundings there radiate)
        auto irradiance = spectral::Spectrum::zero();
        if (!incidentRaytrace.spectralContext->heat)
        {
            const auto cutoff = SceneShader::adaptedVisibilityCutoff(configuration.visibilityCutoff, importance);
            irradiance = spectral::Spectrum{
                entryIrradiance(
                    farSide, incidentRaytrace, visibilityIndex, importance, cutoff,
                    deriveSeed(incidentRaytrace.seed, TranslucentSeed),
                    deriveSeed(incidentRaytrace.strataSeed, TranslucentLightSequenceSeed), diffuseRays, cache, brdf
                )
            };
        }

        // the far side's indirect light, where the hit gathers its own
        if (diffuseRays > Zero<ASizeT>())
        {
            auto interpolated = spectral::Spectrum::zero();
            auto coverage = Zero<Float>();
            if (const auto* const irradianceCache = cache.irradianceCache)
            {
                if (const auto context = irradianceCache->contextIndex(incidentRaytrace.spectralContext);
                    irradianceCache->hasRecords(context))
                {
                    coverage = min(
                        One<Float>(),
                        irradianceCache->interpolate(context, farSide.vertex, farNormal, interpolated) / FullCoverage
                    );
                }
            }
            auto indirect = interpolated * coverage;
            if (coverage < One<Float>())
            {
                const auto lobe = LambertLobe(farNormal);
                indirect += gatherIrradiance(
                    lobe, farSide, farGeometricNormal, incidentRaytrace, maxDistance,
                    diffuseReflectionSamples(configuration.diffuseSamples, visibilityIndex), visibilityIndex,
                    importance, TranslucentRaySeeds, TranslucentSequenceSeed, cache
                ) * (One<Float>() - coverage);
            }
            irradiance += indirect * uniformDiffuseShare(brdf);
        }
        brdf.lighting.translucent = irradiance;
    }

    // The further bounces of heat: the hit of a thermal camera's diffuse ray sends one ray on, as often as its base
    // reflects and sends back heat (Russian roulette by that albedo: what the ray finds counts as it is, so the paths
    // end by themselves, after three hits on average between walls that the air alone cools), up to heatBounces rays
    // in a row. Light has one bounce and
    // the ambient light for the rest; heat has no such stand-in, and what a wall sends on of a heater's warmth warms
    // the next wall. Through a sheet (its translucency) the ray leaves from the far side, as often as that has a share
    void Raytracer::traceHeatBounce(
        const Raytrace& incidentRaytrace, const Float maxDistance, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& configuration = cache.configuration;
        if (incidentRaytrace.heatBounce >= configuration.heatBounces || configuration.diffuseSamples == Zero<ASizeT>()
            || incidentRaytrace.traceDepth >= configuration.maxTraceDepth || maxDistance <= Zero<Float>())
        {
            return;
        }
        // (heat's lanes are alike but for Planck's law: one albedo for all)
        const auto share = uniformDiffuseShare(brdf);
        const auto albedo = min(
            spectral::spectralMax(spectral::Spectrum{brdf.surface.diffusion.data * brdf.diffuseCoupling * share}),
            One<Float>()
        );
        const auto number = x(sequencePoint2D(deriveSeed(incidentRaytrace.seed, HeatBounceSeed), Zero<ASizeT>()));
        if (!(number < albedo))
        {
            return;
        }
        const auto& intersection = brdf.intersection;
        const auto facesViewer = intersection.smoothedNdotI < Zero<Float4>();
        // of the hits that send a ray on, the first share from the far side
        const auto farShare = spectral::spectralMax(brdf.surface.translucency);
        const auto through = number < albedo * farShare;
        auto origin = intersection;
        auto normal = select(facesViewer, intersection.smoothedNormal, -intersection.smoothedNormal);
        auto geometricNormal = select(facesViewer, intersection.surfaceNormal, -intersection.surfaceNormal);
        if (through)
        {
            static_cast<void>(farSideOf(intersection, origin));
            normal = origin.smoothedNormal;
            geometricNormal = origin.surfaceNormal;
        }
        const auto chance = albedo * (through ? farShare : One<Float>() - farShare);
        const auto irradiance = gatherIrradiance(
            LambertLobe(normal), origin, geometricNormal, incidentRaytrace, maxDistance, One<ASizeT>(),
            incidentRaytrace.visibilityIndex, incidentRaytrace.importance, HeatBounceRaySeeds,
            HeatBounceSequenceSeed, cache
        ) * share * (One<Float>() / chance);
        (through ? brdf.lighting.translucent : brdf.lighting.diffuse) += irradiance;
    }

    // Gathers the light of other surfaces at a diffuse hit (one bounce of interreflection): up to diffuseSamples rays
    // in directions of Lambert's distribution around the shading normal (cos(theta) / pi, brdf::sampleLambert), fewer
    // the less the diffuse reflection adds to the pixel. Pi times their mean radiance is the irradiance they bring,
    // which adds to the lights' (applyBRDF reflects diffusion / pi of it). A direction below the surface counts as
    // black, an area light's emissive object too (its light is the shadow rays'); a ray that leaves the scene brings
    // the background. The rays replace the ambient light, the stand-in for the light they gather; their hits trace no
    // diffuse rays and keep it, as the stand-in for the further bounces (Ward's ambient value).
    void Raytracer::traceDiffuseReflection(
        const Raytrace& incidentRaytrace, const Float maxDistance, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& configuration = cache.configuration;
        const auto diffuseWeight = visibleMaxOf(incidentRaytrace, brdf.surface.diffusion.data);
        const auto diffuseImportance = incidentRaytrace.importance * diffuseWeight;
        if (configuration.diffuseSamples == Zero<ASizeT>() || incidentRaytrace.diffuseBounce
            || incidentRaytrace.traceDepth >= configuration.maxTraceDepth || maxDistance <= Zero<Float>()
            || !(diffuseWeight > Zero<Float>()) || belowCutoff(diffuseImportance, configuration.visibilityCutoff))
        {
            return;
        }

        const auto& intersection = brdf.intersection;
        // the normals on the side the ray comes from (smoothedNdotI is the same in every lane)
        const auto facesViewer = intersection.smoothedNdotI < Zero<Float4>();
        const auto N = select(facesViewer, intersection.smoothedNormal, -intersection.smoothedNormal);
        const auto geometricNormal = select(facesViewer, intersection.surfaceNormal, -intersection.surfaceNormal);
        // The background a ray finds, straight or through transmissive surfaces, is shared with an environment
        // light's shadow rays at this hit: none where it is seen from inside its object (sampleEnvironmentLight)
        const auto seenFromOutside = x(intersection.smoothedNdotI) < Zero<Float>();
        auto lightShare = LightShare(
            *configuration.sceneShader, intersection.vertex, N,
            seenFromOutside ? configuration.areaLightRays : Zero<ASizeT>(), configuration.diffuseSamples
        );

        // a scattering medium whose entry points all have their indirect light needs none of the hit's own
        if (brdf.entriesCovered && allTrue(brdf.entryCoverage >= spectral::SpectralVector(EntriesCovered)))
        {
            brdf.lighting.diffuse += spectral::Spectrum{brdf.entryIndirect} * uniformDiffuseShare(brdf);
            brdf.lighting.ambient = spectral::Spectrum::zero();
            return;
        }

        // irradiance caching: the records valid here instead of the rays, where they cover the hit fully; where they
        // cover it partly, blended with the rays by their coverage, so that no seam shows between the two. The
        // primary ray of a record records one where the records don't cover the hit fully yet.
        const auto recording = cache.recording && incidentRaytrace.traceDepth == Zero<ASizeT>();
        auto interpolated = spectral::Spectrum::zero();
        auto coverage = Zero<Float>();
        auto context = Zero<ASizeT>();
        if (const auto* const irradianceCache = cache.irradianceCache)
        {
            context = irradianceCache->contextIndex(incidentRaytrace.spectralContext);
            if (irradianceCache->hasRecords(context))
            {
                coverage = min(
                    One<Float>(),
                    irradianceCache->interpolate(context, intersection.vertex, N, interpolated) / FullCoverage
                );
            }
            if (!(coverage < One<Float>()))
            {
                if (!recording)
                {
                    brdf.lighting.diffuse += withEntryRecords(interpolated, brdf) * uniformDiffuseShare(brdf);
                    brdf.lighting.ambient = spectral::Spectrum::zero();
                }
                return;
            }
        }

        // a record whose cache separates its contexts traces its rays at the contexts of its set, a share at each (a
        // run of the sample sequence: a stride would put its points along a line), and keeps the irradiance of each
        auto* const recordContexts = recording ? cache.recordingContexts : nullptr;
        const auto contextsTraced = recordContexts ? cache.irradianceCache->getContextsPerSet() : One<ASizeT>();
        const auto firstContext = context - context % contextsTraced;
        const auto diffuseVisibilityIndex = incidentRaytrace.visibilityIndex * diffuseWeight;
        const auto samples = recording
                                 ? max(MinRecordRays, configuration.diffuseSamples * RecordRaysPerDiffuseSample)
                                 : diffuseReflectionSamples(configuration.diffuseSamples, diffuseVisibilityIndex);
        // 256 or 16 per diffuse sample, a set at most 8 contexts
        assert(samples % contextsTraced == Zero<ASizeT>());
        const auto raysPerContext = samples / contextsTraced;
        const auto sampleVisibilityIndex = diffuseVisibilityIndex / static_cast<Float>(samples);
        const auto sequenceOffset = sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, DiffuseSequenceSeed));
        UInt8_32 diffuseSeeds;
        const auto lobe = LambertLobe(N);
        const auto cone = incidentRaytrace.cone.hasExtent() ? coneAtHit(incidentRaytrace, brdf) : RayCone();
        // the directions 8 at a time in SIMD lanes, with their cosines to the geometric normal; the rays one by one
        Float3x8 directions;
        // the lanes whose directions go below the surface, as bits
        auto below = Zero<Int_32>();

        auto gathered = spectral::Spectrum::zero();
        // the reciprocal distances of the rays' hits, for a record's harmonic mean distance (rays that leave the scene
        // don't count: through a seam, they would make the record look far from everything)
        auto reciprocalDistances = Zero<Float>();
        auto hits = Zero<Float>();
        // a record's rays, for the limit of its outliers
        auto recordRays = std::vector<spectral::Spectrum, AlignedAllocator<spectral::Spectrum>>();
        if (recording)
        {
            recordRays.reserve(samples);
        }
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % UInt8_32::SIZE;
            if (lane == Zero<ASizeT>())
            {
                diffuseSeeds = deriveSeeds(incidentRaytrace.seed, DiffuseSeeds + static_cast<UInt_32>(sample));

                Float8 xiX, xiY;
                sequencePoints2D(
                    sequenceOffset, stratifiedIndex(incidentRaytrace.stratum, samples, sample), xiX, xiY
                );
                const auto diffuseDirections = lobe.sample(xiX, xiY).directions;
                directions = diffuseDirections;
                below = static_cast<Int_32>(isNegative(
                    dot(diffuseDirections, convert<Float3>(geometricNormal)) <= Zero<Float8>()
                ));
            }
            if ((below & (One<Int_32>() << lane)) != Zero<Int_32>())
            {
                if (recording)
                {
                    // no light: the record's rays keep their places
                    recordRays.push_back(spectral::Spectrum::zero());
                }
                continue;
            }
            const auto direction = convert<Float4>(aos(directions, lane));
            const auto* const rayContext = recordContexts
                                               ? cache.irradianceCache->context(firstContext + sample / raysPerContext)
                                               : incidentRaytrace.spectralContext;

            const auto diffuseRayCast = RayCast(
                Ray(intersection.vertex, direction), incidentRaytrace.rayCast.cullingMask,
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                maxDistance
            );
            auto diffuseRaytrace = Raytrace(
                diffuseRayCast, &intersection, incidentRaytrace.traceDepth + One<ASizeT>(), sampleVisibilityIndex,
                rayContext, diffuseSeeds[lane]
            );
            diffuseRaytrace.within(incidentRaytrace);
            // each ray estimates the whole irradiance: the cutoffs see the diffuse reflection's importance
            diffuseRaytrace.importance = diffuseImportance;
            diffuseRaytrace.glossy = true;
            diffuseRaytrace.diffuseBounce = true;
            diffuseRaytrace.causticPath = true;
            lightShare.direction = direction;
            lightShare.rayDensity = max(dot3(direction, N), Zero<Float>()) * ReciprocalPi<Float>();
            diffuseRaytrace.lightShare = &lightShare;
            diffuseRaytrace.cone = cone.withLobeShare(samples, lightShare.rayDensity);
            const auto diffuseHit = trace(diffuseRaytrace, cache);

            cache.statistics.secondaryRays += One<ASizeT>();
            const auto missed = outOfReach(diffuseRaytrace.rayCast, x(diffuseHit.depth));
            cache.statistics.missedSecondaryRays += static_cast<ASizeT>(missed);
            if (!missed)
            {
                reciprocalDistances += reciprocal(max(x(diffuseHit.depth), std::numeric_limits<Float>::min()));
                hits += One<Float>();
            }

            // the firefly clamp of the glossy rays: a ray that finds a light through a mirror or glass stays bounded
            const auto ray =
                spectral::limitPeak(diffuseHit.color, rayContext->clampWeights, configuration.glossyClamp);
            gathered += ray;
            if (recording)
            {
                recordRays.push_back(ray);
            }
        }
        const auto traced = gathered * (Pi<Float>() / static_cast<Float>(samples));
        if (recording)
        {
            auto& record = *cache.recording;
            // each context's rays, limited to RecordOutlierFactor times their mean
            for (auto offset = Zero<ASizeT>(); offset < contextsTraced; ++offset)
            {
                const auto first = offset * raysPerContext;
                // rays that all leave the scene: the largest radius the clamp allows
                auto limit = Zero<Float>();
                for (auto pass = 0; pass < 2; ++pass)
                {
                    auto peaks = Zero<Float>();
                    for (auto index = first; index < first + raysPerContext; ++index)
                    {
                        const auto peak = spectral::spectralMax(recordRays[index]);
                        peaks += limit > Zero<Float>() ? min(peak, limit) : peak;
                    }
                    limit = RecordOutlierFactor * peaks / static_cast<Float>(raysPerContext);
                }
                auto limited = spectral::Spectrum::zero();
                if (incidentRaytrace.spectralContext->heat)
                {
                    // (heat has no peaks, and what is colder than the air is below 0)
                    for (auto index = first; index < first + raysPerContext; ++index)
                    {
                        limited += recordRays[index];
                    }
                }
                else if (limit > Zero<Float>())
                {
                    for (auto index = first; index < first + raysPerContext; ++index)
                    {
                        limited += spectral::limitPeak(recordRays[index], limit);
                    }
                }
                const auto recorded = limited * (Pi<Float>() / static_cast<Float>(raysPerContext));
                if (recordContexts)
                {
                    recordContexts[offset] = recorded;
                }
                if (firstContext + offset == context)
                {
                    record.irradiance = recorded;
                }
            }
            record.position = intersection.vertex;
            record.normal = N;
            record.radius = hits > Zero<Float>() ? hits / reciprocalDistances : std::numeric_limits<Float>::max();
            record.context = context;
        }
        const auto irradiance = recording || !(coverage > Zero<Float>())
                                    ? traced
                                    : spectral::Spectrum{
                                        interpolated.data * spectral::SpectralVector(coverage)
                                        + traced.data * spectral::SpectralVector(One<Float>() - coverage)
                                    };
        brdf.lighting.diffuse += withEntryRecords(irradiance, brdf) * uniformDiffuseShare(brdf);
        brdf.lighting.ambient = spectral::Spectrum::zero();
    }

    void Raytracer::traceTransmission(
        const Raytrace& incidentRaytrace, const Float maxDistance, const bool leavingMaterial,
        const Float4& transmittedDirection, const bool totalInternalReflection, const Float4* const microfacetEta,
        PixelFeatures* const features, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        // would still be visible, but tracing is not wanted any more, set transmitted to the background; a total
        // internal reflection transmits nothing (a lobe of a weight below 1 doesn't reflect all there either)
        if (incidentRaytrace.traceDepth >= cache.configuration.maxTraceDepth || maxDistance <= Zero<Float>()
            || totalInternalReflection)
        {
            brdf.lighting.transmitted = spectral::Spectrum::zero();
            return;
        }

        spectral::SpectralVector fractionTransmitted;
        if (leavingMaterial)
        {
            // world vacuum does not absorb
            fractionTransmitted = One<spectral::SpectralVector>();
        }
        else
        {
            // the most the material transmits, before the distance through it is known: all, unless it is opaque at
            // every wavelength (no absorption length)
            fractionTransmitted = select(
                maxv(brdf.surface.transmittance.data) > Zero<spectral::SpectralVector>(),
                One<spectral::SpectralVector>(), Zero<spectral::SpectralVector>()
            );
        }
        brdf.fractionTransmitted = fractionTransmitted;

        // check whether it would even make a difference in the image: what the specular lobe and the diffusion leave
        const auto smoothTransmission =
            (One<spectral::SpectralVector>() - brdf.reflectanceCoefficient) * undiffusedShare(brdf);
        const auto transmissionWeight =
            visibleMaxOf(incidentRaytrace, fractionTransmitted) * visibleMaxOf(incidentRaytrace, smoothTransmission);
        const auto transmissionVisibilityIndex = incidentRaytrace.visibilityIndex * transmissionWeight;
        const auto transmissionImportance = incidentRaytrace.importance * transmissionWeight;
        if (belowCutoff(transmissionImportance, cache.configuration.visibilityCutoff))
        {
            brdf.lighting.transmitted = spectral::Spectrum::zero();
            return;
        }

        // What the refracted rays are in: the object they enter, within those the ray is in already, or what is left
        // of these behind the object it leaves; and what absorbs along their way, the object entered or the one
        // around that left (glass within glass), nothing in air. A ray that doesn't cull faces knows no media
        RayMedia beyond;
        const auto* absorbing = leavingMaterial ? nullptr : &brdf.surface.transmittance.data;
        if (!notCulled(incidentRaytrace.rayCast))
        {
            const auto id = reinterpret_cast<ASizeT>(brdf.intersection.object);
            const auto* const media = incidentRaytrace.media;
            // (a branch: few rays are inside anything)
            if (media)
            {
                beyond = *media;
            }
            if (leavingMaterial)
            {
                beyond.leave(id);
                if (const auto* const around = beyond.innermost())
                {
                    absorbing = &around->absorptionLengths;
                }
            }
            else
            {
                beyond.enter(RayMedium::of(id, brdf.surface, media ? media->innermost() : nullptr));
            }
        }

        // a rough dielectric interface refracts through microfacets; otherwise one mirror refraction
        if (microfacetEta)
        {
            traceRoughTransmission(
                incidentRaytrace, maxDistance, leavingMaterial, *microfacetEta, transmissionVisibilityIndex,
                transmissionImportance, beyond, absorbing, cache, brdf
            );
            return;
        }

        // a dispersive dielectric refracts its wavelengths apart; a path that bounced off a diffuse surface refracts by
        // the index of the d line
        if (brdf.surface.dispersive && !incidentRaytrace.diffuseBounce)
        {
            traceDispersedTransmission(
                incidentRaytrace, maxDistance, leavingMaterial, smoothTransmission, transmissionVisibilityIndex,
                transmissionImportance, features, beyond, absorbing, cache, brdf
            );
            return;
        }

        const auto refractedRay = Ray(brdf.intersection.vertex, transmittedDirection);
        const auto refractedRayCast = RayCast(
            refractedRay, cullingBeyond(incidentRaytrace, beyond),
            Size2(reinterpret_cast<ASizeT>(brdf.intersection.object), reinterpret_cast<ASizeT>(brdf.intersection.node)),
            maxDistance
        );
        auto refractedRaytrace = Raytrace(
            refractedRayCast, &brdf.intersection, incidentRaytrace.traceDepth + One<ASizeT>(),
            transmissionVisibilityIndex, incidentRaytrace.spectralContext,
            deriveSeed(incidentRaytrace.seed, TransmissionSeed)
        );
        refractedRaytrace.inMedia(&beyond);
        refractedRaytrace.importance = transmissionImportance;
        refractedRaytrace.glossy = cache.configuration.regularizePaths && incidentRaytrace.glossy;
        refractedRaytrace.diffuseBounce = incidentRaytrace.diffuseBounce;
        refractedRaytrace.heatBounce = incidentRaytrace.heatBounce;
        refractedRaytrace.features = features;
        refractedRaytrace.lanes = incidentRaytrace.lanes;
        refractedRaytrace.lightShare = incidentRaytrace.lightShare;
        refractedRaytrace.bent = bendsOn(incidentRaytrace, leavingMaterial, brdf);
        refractedRaytrace.causticPath = incidentRaytrace.causticPath;
        const auto& etas = brdf.surface.refractionEta;
        refractedRaytrace.cone =
            refractedCone(incidentRaytrace, leavingMaterial ? y(etas) : x(etas), transmittedDirection, brdf);
        if (hasWidth(incidentRaytrace.rayCast))
        {
            takeWidth(refractedRaytrace);
        }

        const auto refractedHit = trace(refractedRaytrace, cache);
        brdf.lighting.transmitted = refractedHit.color * smoothTransmission;
        // now that we have the transmission distance through the material, recompute the fractionTransmitted coefficient
        if (absorbing)
        {
            brdf.fractionTransmitted = beerLambertTransmittance(Float8(refractedHit.depth), *absorbing);
        }

        cache.statistics.secondaryRays += One<ASizeT>();
        cache.statistics.missedSecondaryRays +=
            static_cast<ASizeT>(outOfReach(refractedRaytrace.rayCast, x(refractedHit.depth)));
    }

    // A dispersive dielectric refracts each wavelength by its own index. Where the directions of the ray's lanes spread
    // apart by more than a pixel's angle (RaytracerCache::dispersionThreshold; the lanes' indices fall with the
    // wavelength, so the first and the last lane spread the farthest), the ray splits into groups of neighbouring
    // lanes, as many as the spread asks for (up to one per lane), each refracted by its lanes' mean index and carrying
    // them on (Raytrace::lanes): a group splits again only where its own lanes spread apart. The groups share the
    // transmission's visibility index and importance by their lanes' visibility (SpectralContext::visibility), so that
    // the rays behind the glass take about the samples one ray would; the group that sees the most takes the
    // denoiser's guides. Each group's light and absorption (over its own distance) go to its lanes; lanes that reflect
    // totally refract nothing.
    void Raytracer::traceDispersedTransmission(
        const Raytrace& incidentRaytrace, const Float maxDistance, const bool leavingMaterial,
        const spectral::SpectralVector& smoothTransmission, const Float transmissionVisibilityIndex,
        const Float transmissionImportance, PixelFeatures* const features, const RayMedia& beyond,
        const spectral::SpectralVector* const absorbing, RaytracerCache& cache, BRDFParameters& brdf
    )
    {
        const auto& context = *incidentRaytrace.spectralContext;
        const auto& intersection = brdf.intersection;
        const auto& direction = incidentRaytrace.rayCast.ray.direction;
        // the normal on the side the ray comes from, and the cosine to it (negative)
        const auto leaving = convert<Float4::VectorBoolType>(leavingMaterial);
        const auto normal = select(leaving, -intersection.smoothedNormal, intersection.smoothedNormal);
        const auto NdotI = select(leaving, -intersection.smoothedNdotI, intersection.smoothedNdotI);
        const auto dispersed = DispersedIndices::of(brdf.surface.refractionIndices, leavingMaterial);
        const auto lanes = dispersed.refractingLanes(-x(NdotI)) & incidentRaytrace.lanes;
        brdf.lighting.transmitted = spectral::Spectrum::zero();
        if (lanes == Zero<UInt_32>())
        {
            return;
        }

        // how far the first and the last lane's directions spread apart (the chord between them, about their angle)
        const auto first = static_cast<ASizeT>(std::countr_zero(lanes));
        const auto last = static_cast<ASizeT>(std::bit_width(lanes)) - One<ASizeT>();
        const auto laneCount = last - first + One<ASizeT>();
        // at most one group per lane and dispersionRays groups
        const auto mostGroups = min(laneCount, max(One<ASizeT>(), cache.configuration.dispersionRays));
        auto groups = One<ASizeT>();
        if (mostGroups > One<ASizeT>())
        {
            const auto directions = refractEta(
                Float3x8(convert<Float3>(direction)), Float3x8(convert<Float3>(normal)),
                spectral::SpectralVector(x(NdotI)), dispersed.itoT
            );
            const auto chord = convert<Float4>(aos(directions, last) - aos(directions, first));
            const auto chordSquared = dot3(chord, chord);
            const auto threshold = cache.dispersionThreshold;
            // a branch: most refractions of ordinary glass at ordinary angles may still split, the spread's root is
            // needed only then
            if (chordSquared > threshold * threshold)
            {
                groups = min(
                    mostGroups, static_cast<ASizeT>(vectorization::ceil(vectorization::sqrt(chordSquared) / threshold))
                );
            }
        }

        // the lanes' visibility, of which each group takes its share
        const auto visibility = select(laneRange(first, last), context.visibility, Zero<spectral::SpectralVector>());
        const auto totalVisibility = horizontalSum(visibility);
        // the group whose lanes see the most takes the guides
        auto guideGroup = Zero<ASizeT>();
        auto guideVisibility = Zero<Float>();
        for (auto group = Zero<ASizeT>(); group < groups; ++group)
        {
            const auto groupFirst = first + group * laneCount / groups;
            const auto groupLast = first + (group + One<ASizeT>()) * laneCount / groups - One<ASizeT>();
            const auto groupVisibility = horizontalSum(
                select(laneRange(groupFirst, groupLast), visibility, Zero<spectral::SpectralVector>())
            );
            if (groupVisibility > guideVisibility)
            {
                guideGroup = group;
                guideVisibility = groupVisibility;
            }
        }

        const auto culling = cullingBeyond(incidentRaytrace, beyond);
        const auto bent = bendsOn(incidentRaytrace, leavingMaterial, brdf);
        auto transmitted = Zero<spectral::SpectralVector>();
        auto fractionTransmitted = brdf.fractionTransmitted;
        for (auto group = Zero<ASizeT>(); group < groups; ++group)
        {
            const auto groupFirst = first + group * laneCount / groups;
            const auto groupLast = first + (group + One<ASizeT>()) * laneCount / groups - One<ASizeT>();
            const auto groupLanes = laneRange(groupFirst, groupLast);
            const auto groupCount = static_cast<Float>(groupLast - groupFirst + One<ASizeT>());
            const auto share =
                totalVisibility > Zero<Float>()
                    ? horizontalSum(select(groupLanes, visibility, Zero<spectral::SpectralVector>())) / totalVisibility
                    : One<Float>() / static_cast<Float>(groups);
            const auto groupImportance = transmissionImportance * share;
            if (belowCutoff(groupImportance, cache.configuration.visibilityCutoff))
            {
                continue;
            }
            // the group's mean index of the side the ray goes to per that of its side
            const auto groupEta =
                horizontalSum(select(groupLanes, dispersed.itoT, Zero<spectral::SpectralVector>())) / groupCount;
            const auto groupDirection = refractEta(direction, normal, NdotI, Float4(groupEta));

            const auto refractedRayCast = RayCast(
                Ray(intersection.vertex, groupDirection), culling,
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                maxDistance
            );
            auto refractedRaytrace = Raytrace(
                refractedRayCast, &intersection, incidentRaytrace.traceDepth + One<ASizeT>(),
                transmissionVisibilityIndex * share, incidentRaytrace.spectralContext,
                deriveSeed(incidentRaytrace.seed, DispersionSeeds + static_cast<UInt_32>(groupFirst))
            );
            refractedRaytrace.inMedia(&beyond);
            refractedRaytrace.importance = groupImportance;
            refractedRaytrace.glossy = cache.configuration.regularizePaths && incidentRaytrace.glossy;
            refractedRaytrace.diffuseBounce = incidentRaytrace.diffuseBounce;
            refractedRaytrace.heatBounce = incidentRaytrace.heatBounce;
            refractedRaytrace.features = group == guideGroup ? features : nullptr;
            refractedRaytrace.lanes = laneBits(groupFirst, groupLast);
            refractedRaytrace.lightShare = incidentRaytrace.lightShare;
            refractedRaytrace.bent = bent;
            refractedRaytrace.causticPath = incidentRaytrace.causticPath;
            refractedRaytrace.cone = refractedCone(incidentRaytrace, groupEta, groupDirection, brdf);
            if (hasWidth(incidentRaytrace.rayCast))
            {
                takeWidth(refractedRaytrace);
            }
            const auto refractedHit = trace(refractedRaytrace, cache);

            transmitted = select(groupLanes, refractedHit.color.data * smoothTransmission, transmitted);
            if (absorbing)
            {
                fractionTransmitted = select(
                    groupLanes, beerLambertTransmittance(Float8(refractedHit.depth), *absorbing), fractionTransmitted
                );
            }

            cache.statistics.secondaryRays += One<ASizeT>();
            cache.statistics.missedSecondaryRays +=
                static_cast<ASizeT>(outOfReach(refractedRaytrace.rayCast, x(refractedHit.depth)));
        }
        brdf.lighting.transmitted = spectral::Spectrum{transmitted};
        brdf.fractionTransmitted = fractionTransmitted;
    }

    // Averages refracted rays through microfacet normals drawn from the GGX distribution of visible normals (Walter et
    // al. 2007, sampled as Heitz 2018), each weighted by the masking of its direction (G2 / G1(V), as for the glossy
    // reflection), what its microfacet's Fresnel reflectance (the specular lobe's, its weight included) leaves, the
    // compensation of the multiple scattering between the microfacets and its absorption. A microfacet that reflects
    // totally transmits nothing (its light is in the reflection), and a direction that doesn't cross the surface is
    // masked: both count as black. The refracted lobe is narrower than the reflected one and takes fewer rays
    // (refractedLobeRoughness).
    // A dispersive interface refracts each wavelength by its own index, through microfacets of its own: each sample
    // is refracted by one lane's index (the lanes the ray carries take the samples in turn), and every lane takes it
    // by the balance heuristic over the lanes, its density of the direction per their mean (spectral multiple
    // importance sampling, Wilkie et al. 2014), with its own microfacet's Fresnel reflectance. The rays carry all
    // their lanes on: no more rays than without dispersion, and colour noise only where the lanes' lobes lie apart
    // (option B of the backlog item, a lane per ray, had twenty times the colour noise behind a rough prism of SF11;
    // groups of lanes by their mean index lost half to two thirds of the colours' spread).
    void Raytracer::traceRoughTransmission(
        const Raytrace& incidentRaytrace, const Float maxDistance, const bool leavingMaterial,
        const Float4& interfaceEta, const Float transmissionVisibilityIndex, const Float transmissionImportance,
        const RayMedia& beyond, const spectral::SpectralVector* const absorbing, RaytracerCache& cache,
        BRDFParameters& brdf
    )
    {
        const auto& intersection = brdf.intersection;
        const auto& direction = incidentRaytrace.rayCast.ray.direction;
        const auto V = -direction;
        // the normals on the side the ray comes from, as the mirror refraction takes it from the ray's culling
        const auto leaving = convert<Float4::VectorBoolType>(leavingMaterial);
        const auto N = select(leaving, -intersection.smoothedNormal, intersection.smoothedNormal);
        const auto geometricNormal = select(leaving, -intersection.surfaceNormal, intersection.surfaceNormal);
        const auto eta = xxxx(interfaceEta);
        const auto NoV = dot3(N, V);
        const auto roughness = x(brdf.surface.roughness);
        const auto undiffused = undiffusedShare(brdf);
        // the VNDF samples' weight G2 / G1(V), as for the glossy reflection, with the multiple scattering between the
        // microfacets compensated
        const auto lobe = GGXRefractionLobe(N, V, roughness, x(eta));
        const auto compensation = brdf.fresnel.multipleScattering(max(NoV, Zero<Float>()), roughness);

        // the refracted lobe takes as many rays as a reflected lobe of its width
        const auto samples = glossyReflectionSamples(
            cache.configuration.glossySamples, transmissionVisibilityIndex,
            brdf::refractedLobeRoughness(roughness, x(eta))
        );
        const auto sampleVisibilityIndex = transmissionVisibilityIndex / static_cast<Float>(samples);
        const auto sequenceOffset =
            sequenceOffset2D(deriveSeed(incidentRaytrace.strataSeed, TransmissionSequenceSeed));
        const auto culling = cullingBeyond(incidentRaytrace, beyond);
        const auto bent = bendsOn(incidentRaytrace, leavingMaterial, brdf);

        // a dispersive interface (not after a diffuse bounce, as the mirror refraction): the lanes the ray carries are
        // the strategies, which the samples take in turn (from one of the pixel's sample sequence on, so that its
        // sub-samples take them alike); each lane weighs each sample by its own density of the direction per the
        // strategies' mean
        const auto dispersive = brdf.surface.dispersive && !incidentRaytrace.diffuseBounce;
        const auto etaItoT = dispersive ? DispersedIndices::of(brdf.surface.refractionIndices, leavingMaterial).itoT
                                        : spectral::SpectralVector(x(eta));
        const auto firstLane = static_cast<ASizeT>(std::countr_zero(incidentRaytrace.lanes));
        const auto strategies = static_cast<ASizeT>(std::bit_width(incidentRaytrace.lanes)) - firstLane;
        const auto rayLanes = laneRange(firstLane, firstLane + strategies - One<ASizeT>());
        auto firstStrategy = Zero<ASizeT>();
        if (dispersive)
        {
            firstStrategy = (static_cast<ASizeT>(incidentRaytrace.stratum) * samples
                             + static_cast<ASizeT>(deriveSeed(incidentRaytrace.strataSeed, DispersionStrategySeed)))
                % strategies;
        }

        // the samples 8 at a time in SIMD lanes: their microfacet normals, refracted directions, cosines and masking,
        // and whether they transmit; the rays one by one
        Float3x8 directions;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 maskings;
        Float8 sampleDensities;
        auto transmitting = Zero<Int_32>();

        auto transmitted = spectral::Spectrum::zero();
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                Float8 xiX, xiY;
                sequencePoints2D(
                    sequenceOffset, stratifiedIndex(incidentRaytrace.stratum, samples, sample), xiX, xiY
                );
                LobeSamples lobeSamples;
                if (dispersive)
                {
                    // each sample refracted by its strategy's index: the ray's lanes from the block's first sample's
                    // on, around their count
                    const auto count = Float8(static_cast<Float>(strategies));
                    const auto places =
                        laneNumbers() + Float8(static_cast<Float>((firstStrategy + sample) % strategies));
                    const auto strategyLanes = convert<Int8>(places - count * floor(places / count))
                        + Int8(static_cast<Int8::ValueType>(firstLane));
                    lobeSamples = lobe.sample(xiX, xiY, gather(&etaItoT[Zero<ASizeT>()], strategyLanes));
                }
                else
                {
                    lobeSamples = lobe.sample(xiX, xiY);
                    fresnelTerms = brdf.fresnel.angularTerms(lobeSamples.fresnelCosines);
                }
                const auto& refractedDirections = lobeSamples.directions;
                // a microfacet that reflects totally refracts into the zero vector: its cosine isn't positive
                const auto NoT = -dot(refractedDirections, convert<Float3>(N));
                const auto crosses = dot(refractedDirections, convert<Float3>(geometricNormal)) < Zero<Float8>();
                transmitting = static_cast<Int_32>(isNegative((NoT > Zero<Float8>()) & crosses));
                directions = refractedDirections;
                maskings = lobeSamples.weights;
                sampleDensities = lobeSamples.densities;
            }
            if ((transmitting & (One<Int_32>() << lane)) == Zero<Int_32>())
            {
                continue;
            }
            const auto refracted = convert<Float4>(aos(directions, lane));
            auto weight = spectral::SpectralVector(maskings[lane]) * undiffused * compensation;
            if (dispersive)
            {
                // the balance heuristic over the lanes' refractions, one strategy per sample (spectral multiple
                // importance sampling, Wilkie et al. 2014): a lane's value of the direction per the strategies' mean
                // density is its sample weight (the masking, the same for all) times its density per their mean; with
                // what its own microfacet's Fresnel reflectance leaves
                Float8 fresnelCosines;
                const auto densities =
                    select(rayLanes, lobe.densities(refracted, etaItoT, fresnelCosines), Zero<Float8>());
                const auto total = horizontalSumv(densities);
                const auto shares = select(
                    total > Zero<Float8>(), densities * Float8(static_cast<Float>(strategies)) / total, Zero<Float8>()
                );
                weight = weight * shares
                    * (One<spectral::SpectralVector>() - brdf.fresnel.reflectanceAt(fresnelCosines));
            }
            else
            {
                weight = weight * (One<spectral::SpectralVector>() - brdf.fresnel.reflectanceOf(fresnelTerms[lane]));
            }

            const auto refractedRayCast = RayCast(
                Ray(intersection.vertex, refracted), culling,
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                maxDistance
            );
            auto refractedRaytrace = Raytrace(
                refractedRayCast, &intersection, incidentRaytrace.traceDepth + One<ASizeT>(), sampleVisibilityIndex,
                incidentRaytrace.spectralContext,
                deriveSeed(incidentRaytrace.seed, RoughTransmissionSeeds + static_cast<UInt_32>(sample))
            );
            refractedRaytrace.inMedia(&beyond);
            // each ray estimates the whole transmission, at every lane the ray carries
            refractedRaytrace.importance = transmissionImportance;
            refractedRaytrace.glossy = cache.configuration.regularizePaths && incidentRaytrace.glossy;
            refractedRaytrace.diffuseBounce = incidentRaytrace.diffuseBounce;
            refractedRaytrace.heatBounce = incidentRaytrace.heatBounce;
            refractedRaytrace.lanes = incidentRaytrace.lanes;
            refractedRaytrace.lightShare = incidentRaytrace.lightShare;
            refractedRaytrace.bent = bent;
            refractedRaytrace.causticPath = incidentRaytrace.causticPath;
            // a ray stands for its share of the lobe, besides the smooth refraction's cone
            refractedRaytrace.cone = refractedCone(incidentRaytrace, x(eta), refracted, brdf)
                                         .withLobeShare(samples, sampleDensities[lane]);
            const auto refractedHit = trace(refractedRaytrace, cache);

            const auto absorption = absorbing
                                        ? beerLambertTransmittance(Float8(refractedHit.depth), *absorbing)
                                        : One<spectral::SpectralVector>();
            transmitted += spectral::Spectrum{refractedHit.color.data * absorption * weight};

            cache.statistics.secondaryRays += One<ASizeT>();
            cache.statistics.missedSecondaryRays +=
                static_cast<ASizeT>(outOfReach(refractedRaytrace.rayCast, x(refractedHit.depth)));
        }
        // the absorption is in each ray's share already
        brdf.lighting.transmitted = transmitted * (One<Float>() / static_cast<Float>(samples));
        brdf.fractionTransmitted = One<spectral::SpectralVector>();
    }
}
