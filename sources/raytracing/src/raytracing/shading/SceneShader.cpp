#include "raytracing/shading/SceneShader.h"
#include "../../stdafx.h"

#include "raytracing/common/StatisticsCookie.h"
#include "raytracing/shading/BoxLightFaces.h"
#include "raytracing/shading/ObjectShader.h"
#include "raytracing/shading/PhotometricProfile.h"
#include "raytracing/shading/PortalView.h"
#include "raytracing/shading/ShadowAgreement.h"
#include "raytracing/shading/SphereLightCap.h"
#include "raytracing/shading/SpotHullWays.h"
#include "raytracing/shading/shaders/CloudedSkyShader.h"
#include "raytracing/shading/shaders/EnvironmentLight.h"
#include "raytracing/shading/shaders/SkyShader.h"
#include "raytracing/shading/SpotLightPatch.h"
#include "raytracing/shading/beer_lambert_transmittance.h"
#include "raytracing/shading/caustics/CausticMap.h"
#include "raytracing/common/RefractionIndices.h"
#include "raytracing/shading/caustics/bends_light.h"
#include "raytracing/shading/fog/Fog.h"
#include "raytracing/shading/fog/FogContext.h"
#include "raytracing/shading/half_angle_sum.h"
#include "raytracing/shading/heat/CloudWarmth.h"
#include "raytracing/shading/heat/SkyCourse.h"
#include "raytracing/shading/heat/radiometer.h"
#include "raytracing/shading/spectral/SensorResponse.h"
#include "raytracing/shading/spectral/spectrum.h"
#include "raytracing/shading/water/CausticNets.h"

#include <algorithm>
#include <bit>
#include <cassert>
#include <limits>

// #define DISABLE_SHADOWING

namespace raytracer
{
    namespace
    {
        // How far (m) around a ray's start the air may be a room's (veilOfAir)
        constexpr auto RoomSize = static_cast<Float>(20);

        // The shader of a transmissive occluder, or nullptr. Every object a ray hits is its shader; one that can't
        // transmit (ObjectShader::mayTransmit) blocks the light without a sample (the checked cast and the sample at
        // every occluder took up to 1.9 % of a render).
        [[nodiscard]] const ObjectShader* transmissiveShader(const SceneIntersection& intersection) noexcept
        {
            assert(dynamic_cast<const ObjectShader*>(intersection.object));
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
            const auto* const shader = static_cast<const ObjectShader*>(intersection.object);
            return shader->mayTransmit() && anyTrue3(shader->sampleTransmittance(intersection) > Zero<Float4>())
                       ? shader
                       : nullptr;
        }

        // What an interface of a transmissive object lets pass, as a camera ray's transmission there has it: what its
        // specular lobe leaves (the exact Fresnel reflectance of the object's indices times the lobe's weight, eta as
        // the object gives it: z outside, w inside), and of that what its diffusion leaves. The straight shadow ray's
        // cosine is the light's angle on the outer side: where it enters the object (the shadow ray's exit), and by
        // reciprocity where it leaves (the refracted light inside meets that surface at the transmitted angle, as the
        // straight chord of a sphere has it).
        spectral::SpectralVector interfaceTransmission(
            const ObjectShader& shader, const SceneIntersection& at, const Float4& eta,
            const SpectralContext& spectralContext, const Float4& cosine
        ) noexcept
        {
            auto lobe =
                brdf::SpecularFresnel::dielectricInterface(shader.reflectanceAt(at, spectralContext).data, eta);
            if (const auto film = shader.filmAt(at, spectralContext))
            {
                lobe = lobe.filmed(*film);
            }
            const auto undiffused = max(
                One<spectral::SpectralVector>() - shader.diffusionAt(at, spectralContext).data,
                Zero<spectral::SpectralVector>()
            );
            const auto cosTheta = min(abs(cosine), One<Float4>());
            return (One<spectral::SpectralVector>() - lobe.reflectance(cosTheta)) * undiffused;
        }

        // What the specular lobe leaves of light from the direction at the cosine to the normal, for the diffuse base
        // under it (Kelemen and Szirmay-Kalos 2001; Raytracer::trace couples the base to the view direction); 1
        // without a lobe
        spectral::SpectralVector diffuseShare(
            const brdf::SpecularFresnel& fresnel, const Float roughness, const Float cosine
        ) noexcept
        {
            if (!fresnel.reflects())
            {
                return One<spectral::SpectralVector>();
            }
            return One<spectral::SpectralVector>() - fresnel.directionalAlbedo(max(cosine, Zero<Float>()), roughness);
        }

        // The same for the 8 cosines of a block of samples: the albedo tables' values for all of them at once
        // (nothing without a lobe), and the share of one lane from them
        [[nodiscard]] brdf::SpecularFresnel::AlbedoTerms diffuseShareTerms(
            const brdf::SpecularFresnel& fresnel, const Float roughness, const Float8& cosines
        ) noexcept
        {
            if (!fresnel.reflects())
            {
                return {};
            }
            return fresnel.albedoTerms(max(cosines, Zero<Float8>()), roughness);
        }

        spectral::SpectralVector diffuseShareOf(
            const brdf::SpecularFresnel& fresnel, const brdf::SpecularFresnel::AlbedoTerms& terms, const ASizeT lane
        ) noexcept
        {
            if (!fresnel.reflects())
            {
                return One<spectral::SpectralVector>();
            }
            return One<spectral::SpectralVector>() - fresnel.directionalAlbedoOf(terms, lane);
        }

        // The density of the glossy reflection rays (Raytracer::traceGlossyReflection, sampled from the lobe) in 8
        // directions at once, one per SIMD lane, with their cosines to the smoothed normal (NoL) and the surface
        // normal: 0 where the rays don't contribute, below the surface, and for an intersection seen from inside its
        // object, whose rays go to the other side
        Float8 glossyRayPdf(
            const SceneIntersection& intersection, const Lobe& lobe, const Float3x8& directions, const Float8& NoL,
            const Float8& surfaceCosine
        ) noexcept
        {
            if (!(x(intersection.smoothedNdotI) < Zero<Float>()))
            {
                return Zero<Float8>();
            }
            const auto above = (NoL > Zero<Float8>()) & (surfaceCosine > Zero<Float8>());
            return select(above, lobe.density(directions), Zero<Float8>());
        }

        // The lobe's value and the cosine its Fresnel reflectance takes for light from one direction, of a source of
        // the spread (Lobe::value)
        struct HighlightFrom
        {
            Float value;
            Float fresnelCosine;
        };

        [[nodiscard]] HighlightFrom highlightFrom(const Lobe& lobe, const Float4& L, const Float spread) noexcept
        {
            const auto directions = Float3x8(convert<Float3>(L));
            return {x1(lobe.value(directions, spread)), x1(lobe.fresnelCosines(directions))};
        }

        // The sine of the angular radius of a sphere that fills the solid angle: a light's spread for the lobe
        [[nodiscard]] Float spreadOf(const Float solidAngle) noexcept
        {
            return vectorization::sqrt(solidAngle / Pi<Float>());
        }

        // A sphere light's radiance per its emittance: the intensity spread over the sphere's cross section
        [[nodiscard]] Float sphereLightRadianceScale(const LightInfo& light) noexcept
        {
            return One<Float>() / (Pi<Float>() * sqr(light.radius));
        }

        // The largest squared sine of a sphere light's angular radius: from inside the sphere, nearly all directions
        constexpr auto MaxSphereSinSqr = static_cast<Float>(0.9999);
        // its root
        constexpr auto MaxSphereSin = static_cast<Float>(0.99995);

        // the fixed points of a form light's surface that its highlight without shadow rays comes from one of
        constexpr ASizeT SurfaceHighlightPoints = 64;

        // A spot light with an emitter of an area, which samplePatchLight lights
        [[nodiscard]] bool isAreaSpot(const LightInfo& light) noexcept
        {
            return light.isSpot() && !light.spot->pointEmitter();
        }

        // the largest sample value below 1
        constexpr auto BelowOne = static_cast<Float>(0.99999994);

        // The most a light's radiance gets per its emittance: a photometric opening's in its brightest direction, an
        // image's brightest value, a falloff's straight ahead
        [[nodiscard]] Float radianceBoundOf(const LightInfo& light) noexcept
        {
            return light.isPhotometric() ? light.photometric->radianceBound()
                : light.surface          ? light.surface->radianceBound()
                                         : One<Float>();
        }

        // The lanes of a block of samples that count: those with a weight, up to the number of samples left
        [[nodiscard]] UInt_32 takenLanes(const Int_32 weighted, const ASizeT samplesLeft) noexcept
        {
            const auto lanes = static_cast<UInt_32>(weighted);
            return samplesLeft < Float8::SIZE ? lanes & ((One<UInt_32>() << samplesLeft) - One<UInt_32>()) : lanes;
        }

        // The density per area with which a light's table of its images' brightness gives a point of its surface
        // (The table's code isn't inlined into the samplers and densities that every area light's hit runs: inlined,
        // the Luminaires scene, which has no image, took 1.4 % more CPU time in paired runs)
        [[nodiscard]] ARCH_NOINLINE Float tableDensity(const LightInfo& light, const Float4& point) noexcept
        {
            Float3x8 normals;
            return x1(light.surface->densitiesAt(light, Float3x8(convert<Float3>(point - light.position)), normals));
        }

        // That density per solid angle, for a point of the surface (from the light's position) in a direction at a
        // distance: per area there, by the surface's cosine
        [[nodiscard]] ARCH_NOINLINE Float tableDirectionDensity(
            const LightInfo& light, const Float4& fromCenter, const Float4& direction, const Float distance
        ) noexcept
        {
            Float3x8 normals;
            const auto perArea = x1(light.surface->densitiesAt(light, Float3x8(convert<Float3>(fromCenter)), normals));
            const auto surfaceCosine = -dot3(convert<Float4>(aos(normals, Zero<ASizeT>())), direction);
            const auto seenCosine =
                light.surface->glowsFromBothSides() ? vectorization::abs(surfaceCosine) : surfaceCosine;
            return seenCosine > Zero<Float>() ? perArea * sqr(distance) / seenCosine : Zero<Float>();
        }

        // 8 points of a disc or tube light with a table, seen from a hit: their directions, cosines at the hit,
        // densities per solid angle, the irradiance's weights and their distances
        struct TablePatchPoints
        {
            Float3x8 toPoints;
            Float3x8 directions;
            Float8 NoLs;
            Float8 densities;
            Float8 weights;
            Float8 distances;
        };

        // Half of the points by the outline (where their rays meet the surface), half by the table, each weighed by
        // the density of the two together
        ARCH_NOINLINE void tablePatchPoints(
            const LightInfo& light, const SpotLightPatch& patch, const Float4& fromShutter, const Float4& N,
            const bool bothSides, const Float8& xiX, const Float8& xiY, Float8& pointBounces, TablePatchPoints& points
        ) noexcept
        {
            const auto* const lightSurface = light.surface.get();
            const auto fromTable = xiX >= Half<Float8>();
            const auto xi = min(select(fromTable, xiX + xiX - One<Float8>(), xiX + xiX), Float8(BelowOne));
            const auto toOutline = patch.samplePoints(xi, xiY, pointBounces);
            const auto outlineDirections = toOutline / vectorization::sqrt(dot(toOutline, toOutline));
            const auto byTable = lightSurface->samplePoints(light, xi, xiY);
            const auto center = Float3x8(convert<Float3>(fromShutter));
            points.toPoints = select(
                fromTable, byTable.fromCenter - center, outlineDirections * patch.shutterDistances(outlineDirections)
            );
            const auto distancesSquared = dot(points.toPoints, points.toPoints);
            points.distances = vectorization::sqrt(distancesSquared);
            points.directions = points.toPoints / points.distances;
            points.NoLs = dot(points.directions, convert<Float3>(N));
            Float3x8 surfaceNormals;
            const auto tableDensities = lightSurface->densitiesAt(light, points.toPoints + center, surfaceNormals);
            const auto cosines = -dot(surfaceNormals, points.directions);
            const auto surfaceCosines = bothSides ? abs(cosines) : cosines;
            // the outline's density there: its plane's point per its area
            const auto outlineCosines = -dot(points.directions, convert<Float3>(patch.normal));
            const auto lightsHit = (!fromTable | (byTable.densities > Zero<Float8>())) & (points.NoLs > Zero<Float8>())
                & (surfaceCosines > Zero<Float8>()) & (outlineCosines > Zero<Float8>())
                & (points.distances < Float8(Infinity<Float>()));
            const auto toPlane = Float8(patch.height) / outlineCosines;
            points.densities = (toPlane * toPlane / (outlineCosines * Float8(patch.totalArea))
                                + tableDensities * distancesSquared / surfaceCosines)
                * Half<Float8>();
            points.weights = select(lightsHit, points.NoLs / points.densities, Zero<Float8>());
        }

        // A light of a shape that lights as its outline: a disc or tube light, a convex form light
        [[nodiscard]] bool isOutlinedLight(const LightInfo& light) noexcept
        {
            return light.isShape() || (light.isForm() && light.form->convex());
        }

        // The share of the hits of diffuse rays that sample a disc, tube or form light which is probably hidden there:
        // it halves the render time with 16 such lights, most of them hidden, for 3 to 5 % more noise. Few lights are
        // always sampled, as the ray that tells costs about what it saves.
        constexpr auto HiddenLightShare = static_cast<Float>(0.25);
        constexpr ASizeT AlwaysSampledLights = 4;

        // A light that samplePatchLight lights: a spot with an emitter of an area, a light of an outline
        [[nodiscard]] bool isPatchLight(const LightInfo& light) noexcept
        {
            return isAreaSpot(light) || isOutlinedLight(light);
        }

        // A light that sampleSurfaceLight lights: a form light that isn't convex or flat-sided
        [[nodiscard]] bool isSurfaceLight(const LightInfo& light) noexcept
        {
            return light.isForm() && !light.form->convex();
        }

        // The most that the radiance of a photometric opening's points towards a hit may differ, per the largest, for
        // the previews' first shadow rays to decide for all (areaLightFirstRays): the light is then the mean of the
        // first block's 8 points' radiance in place of all 16
        constexpr auto EvenRadianceSpread = static_cast<Float>(0.25);

        // What a coloured gobo's colour (GoboTransmission: each channel's transmission) leaves of the light per
        // wavelength, per what its peak channel leaves, which the samples carry: a gel of that colour per the peak (the
        // upsampling isn't linear: the colour per the peak, upsampled, is another spectrum of that colour); 1 for white
        spectral::SpectralVector goboShare(
            const bool colored, const Float4& color, const SpectralContext& spectralContext
        ) noexcept
        {
            if (!colored)
            {
                return One<spectral::SpectralVector>();
            }
            // an opaque point's colour is black: 0 per the smallest peak
            const auto peak = max(max3v(color), Float4(std::numeric_limits<Float>::min()));
            return spectralContext.reflectanceFromRGB(color).data / spectral::SpectralVector(peak);
        }

        // The most irradiance per radiance a patch light brings: that of its patch's parts (the images of a mirrored
        // hull times its reflectance, at most reflectanceMax per bounce)
        [[nodiscard]] Float patchIrradianceBound(const SpotLightPatch& patch, const Float reflectanceMax) noexcept
        {
            auto bound = patch.projectedSolidAngle;
            for (const auto& image : patch.images)
            {
                bound += std::pow(reflectanceMax, static_cast<Float>(image.bounces)) * image.projectedSolidAngle;
            }
            return bound;
        }

        // The most irradiance per radiance the traced bounces of a spot's mirrored hull bring to a point (fromShutter,
        // relative to the shutter's center, height over its plane): all of the opening glowing with the light of the
        // fewest bounces that are traced; 0 for a hull that doesn't mirror and behind the shutter
        [[nodiscard]] Float tracedIrradianceBound(
            const SpotLightGeometry& spot, const Float4& fromShutter, const Float height, const Float4& N,
            const Float reflectanceMax
        ) noexcept
        {
            if (!spot.hasReflector() || !(height > Zero<Float>()))
            {
                return Zero<Float>();
            }
            // the opening's nearest point and its highest over the horizon, at most its reach from its center
            const auto disc = spot.shutterShape == SpotShape::Disc;
            const auto half = spot.shutterHalfSize * Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>());
            const auto reach = disc ? x(half) : length3(half);
            const auto distance = length3(fromShutter);
            const auto nearest = max(distance - reach, height);
            const auto cosine = min((reach - dot3(N, fromShutter)) / nearest, One<Float>());
            if (!(cosine > Zero<Float>()))
            {
                return Zero<Float>();
            }
            return std::pow(reflectanceMax, static_cast<Float>(spot.untracedBounces() + One<ASizeT>()))
                * min(spot.shutterArea() * cosine / sqr(nearest), Pi<Float>());
        }

        // The points of the opening a mirrored hull's traced bounces come from without samples: the same for every
        // point, so that the light is smooth
        constexpr ASizeT HullQuadraturePoints = 64;

        // The irradiance from a sphere of radiance 1 cut by the horizon, its exact form factor times pi (Snyder 1996,
        // "Area light sources for real-time graphics"; Lagarde and de Rousiers 2014, "Moving Frostbite to PBR"), from
        // the cosine between the normal and the direction to its center and the squared sine of its angular radius,
        // (r / d)^2. Where the horizon doesn't cut it, pi (r / d)^2 cos(theta), or 0 below the horizon.
        [[nodiscard]] Float sphereIrradiance(const Float cosTheta, const Float sinSigmaSqr) noexcept
        {
            if (sqr(cosTheta) > sinSigmaSqr)
            {
                return Pi<Float>() * sinSigmaSqr * max(cosTheta, Zero<Float>());
            }
            const auto sinTheta = vectorization::sqrt(max(Zero<Float>(), One<Float>() - sqr(cosTheta)));
            const auto x = vectorization::sqrt(One<Float>() / sinSigmaSqr - One<Float>());
            const auto y = clamp(-x * cosTheta / sinTheta, NegativeOne<Float>(), One<Float>());
            const auto rootY = vectorization::sqrt(max(Zero<Float>(), One<Float>() - sqr(y)));
            const auto sinThetaSqrtY = sinTheta * rootY;
            // acos(y) and atan(sinThetaSqrtY / x) as the angles of the points (y, rootY) and (x, sinThetaSqrtY), in
            // two lanes of one atan2: 14 ns against the 31 ns of std::acos and std::atan
            const auto angles = vectorization::atan2(
                Float4(y, x, One<Float>(), One<Float>()), Float4(rootY, sinThetaSqrtY, Zero<Float>(), Zero<Float>())
            );
            const auto irradiance =
                (cosTheta * vectorization::x(angles) - x * sinThetaSqrtY) * sinSigmaSqr + vectorization::y(angles);
            return max(irradiance, Zero<Float>());
        }
    }

    SceneShader::SceneShader() noexcept = default;

    SceneShader::SceneShader(std::unique_ptr<const KDTreeTraverser<SceneIntersection>> treeTraverser) noexcept
        : SceneGeometry(std::move(treeTraverser))
    {
    }

    SceneShader::~SceneShader() = default;

    bool SceneShader::samplesImages() const noexcept
    {
        return backgroundShader && backgroundShader->samplesImage();
    }

    const SceneShader::BackgroundShader* SceneShader::getBackgroundShader() const noexcept
    {
        return backgroundShader.get();
    }

    void SceneShader::setBackgroundShader(std::unique_ptr<const BackgroundShader> value)
    {
        backgroundShader = std::move(value);
        backgroundEnvironment = dynamic_cast<const EnvironmentLight*>(backgroundShader.get());
        backgroundClouds = dynamic_cast<const CloudedSkyShader*>(backgroundShader.get());
        cloudsBase = backgroundClouds ? backgroundClouds->getClouds().lowest() : std::numeric_limits<Float>::max();
        cloudsAlone =
            backgroundClouds ? backgroundClouds->getClouds().lowestBase() : std::numeric_limits<Float>::max();
        backgroundSky = backgroundClouds ? &backgroundClouds->getClearSky()
                                         : dynamic_cast<const SkyShader*>(backgroundShader.get());
        clearDistance = backgroundSky ? backgroundSky->clearDistance() : std::numeric_limits<Float>::max();
        if (!portalList.empty())
        {
            buildEnvironmentPortals();
        }
        measureEnvironment();
    }

    void SceneShader::setFog(const std::span<const FogVolume> volumes)
    {
        auto prepared = std::make_shared<const Fog>(volumes);
        fog = prepared->count() > Zero<ASizeT>() ? std::move(prepared) : nullptr;
        heatFog = nullptr;
        if (fog)
        {
            std::vector<FogVolume> ofHeat(volumes.begin(), volumes.end());
            for (auto& volume : ofHeat)
            {
                volume.distance = volume.heatShare > Zero<Float>() ? volume.distance / volume.heatShare
                                                                   : std::numeric_limits<Float>::infinity();
            }
            auto preparedHeat = std::make_shared<const Fog>(ofHeat);
            heatFog = preparedHeat->count() > Zero<ASizeT>() ? std::move(preparedHeat) : nullptr;
        }
        measureEnvironment();
    }

    const Fog* SceneShader::getFog() const noexcept
    {
        return fog.get();
    }

    const Fog* SceneShader::getHeatFog() const noexcept
    {
        return heatFog.get();
    }

    void SceneShader::setGlows(GlowList value) noexcept
    {
        glows = std::move(value);
    }

    const SceneShader::GlowList& SceneShader::getGlows() const noexcept
    {
        return glows;
    }

    void SceneShader::measureEnvironment()
    {
        // twice what a surface facing up and one facing down get: exact for an even radiance (pi for 4 pi)
        environmentFluence = fog && backgroundEnvironment && !backgroundEnvironment->black()
            ? Two<Float>() * (backgroundEnvironment->irradiance(OneY<Float4>())
                              + backgroundEnvironment->irradiance(-OneY<Float4>()))
            : Zero<Float>();
    }

    RGBS SceneShader::getAmbientLight() const noexcept
    {
        return ambientLight;
    }

    void SceneShader::setAmbientLight(const RGBS& value) noexcept
    {
        ambientLight = value;
        ambientSpectrum.reset();
    }

    void SceneShader::setAmbientLight(const RGBS& value, const UInt_32 spectrum, const Float scale) noexcept
    {
        ambientLight = value;
        ambientSpectrum = spectrum;
        ambientScale = scale;
    }

    const SceneShader::LightsCollection& SceneShader::getLights() const noexcept
    {
        return lights;
    }

    SceneShader::LightsCollection& SceneShader::getLights() noexcept
    {
        return lights;
    }

    const SceneShader::ColorSpectra& SceneShader::getColorSpectra() const noexcept
    {
        return colorSpectra;
    }

    namespace
    {
        // What the contexts know of a colour spectrum that is light: its luminance, or that only sensors see it
        [[nodiscard]] Float colorLightLuminance(const spectral::CumulativeSpectrum& spectrum) noexcept
        {
            const auto luminance = y(spectrum.xyz());
            return luminance > Zero<Float>() ? luminance : NegativeOne<Float>();
        }
    }

    UInt_32
    SceneShader::addColorSpectrum(std::shared_ptr<const spectral::CumulativeSpectrum> spectrum, const bool light)
    {
        // a linear search, once per material channel compiled: the scenes have few spectra
        if (const auto found = std::ranges::find(colorSpectra, spectrum); found != colorSpectra.end())
        {
            const auto index = static_cast<UInt_32>(found - colorSpectra.begin());
            if (light)
            {
                colorLightLuminances[index] = colorLightLuminance(**found);
            }
            return index;
        }
        colorLightLuminances.push_back(light ? colorLightLuminance(*spectrum) : Zero<Float>());
        colorSpectra.push_back(std::move(spectrum));
        return static_cast<UInt_32>(colorSpectra.size() - 1);
    }

    void SceneShader::setColorSpectrum(
        const UInt_32 index, std::shared_ptr<const spectral::CumulativeSpectrum> spectrum, const bool light
    ) noexcept
    {
        colorLightLuminances[index] = light ? colorLightLuminance(*spectrum) : Zero<Float>();
        colorSpectra[index] = std::move(spectrum);
    }

    const HeatSurroundings& SceneShader::getHeatSurroundings() const noexcept
    {
        return heatSurroundings;
    }

    void SceneShader::setHeatSurroundings(const HeatSurroundings& value) noexcept
    {
        heatSurroundings = value;
        metersPerUnit = One<Float>() / max(value.unitsPerMeter, std::numeric_limits<Float>::min());
    }

    const std::vector<Float>& SceneShader::getColorLightLuminances() const noexcept
    {
        return colorLightLuminances;
    }

    void SceneShader::clearColorSpectra() noexcept
    {
        colorSpectra.clear();
        colorLightLuminances.clear();
    }

    SpectralContext SceneShader::createSpectralContext(
        const Float heroLambda, const Float bandwidth, const spectral::SensorResponse* const sensor,
        const UnsampledFogLights* const unsampledFog
    ) const
    {
        if (sensor && sensor->getRange().isThermal())
        {
            // heat has no lights: every surface is a source, and the light warms them
            if (heatSurroundings.clouds)
            {
                heatSurroundings.clouds->prepare();
            }
            auto light = std::shared_ptr<const SpectralContext>();
            if (heatSurroundings.illuminance > Zero<Float>()
                && (!lights.empty() || environment() || heatSurroundings.skyCourse
                    || anyTrue3(ambientLight.value > Zero<Float4>())))
            {
                const auto sees = radiometer();
                const auto& range = sees->getRange();
                auto itsContext = createSpectralContext(range.heroAt(Half<Float>()), range.step(), sees.get());
                if (const auto* const course = heatSurroundings.skyCourse.get())
                {
                    course->prepare(itsContext);
                    itsContext.skyCourse = course;
                }
                light = std::make_shared<const SpectralContext>(std::move(itsContext));
            }
            auto thermal = SpectralContext(heroLambda, bandwidth, sensor);
            thermal.heat.emplace(thermal.wavelengths, heatSurroundings, std::move(light));
            // a sun whose disc shows is a blackbody of its surface's temperature, behind what the air lets through
            constexpr auto SunKelvin = static_cast<Float>(5772);
            for (const auto& itsLight : lights)
            {
                if (itsLight->showsDisc && itsLight->isDirectional()
                    && itsLight->angularSolidAngle() > Zero<Float>())
                {
                    thermal.discs.push_back(SpectralContext::Disc{
                        itsLight->direction, SpectralContext::chordSquaredOf(*itsLight),
                        thermal.heat->blackbody(SunKelvin) * thermal.heat->passedBySky(itsLight->direction),
                        itsLight->discDistance
                    });
                }
            }
            return thermal;
        }
        const auto contextAt = [this, sensor](
            const Float lambda, const Float halfWidth, const std::vector<std::unique_ptr<LightInfo>>& itsLights
        )
        {
            auto context = SpectralContext(
                lambda, ambientLight, itsLights, halfWidth, colorSpectra, colorLightLuminances, sensor
            );
            if (ambientSpectrum)
            {
                context.ambient = context.colorSpectrum(*ambientSpectrum) * ambientScale;
            }
            if (backgroundSky)
            {
                backgroundSky->giveAir(context);
            }
            return context;
        };
        auto context = contextAt(heroLambda, bandwidth, lights);
        if (fog)
        {
            // (without the lights' set-up, their lanes and tree: the fog asks for their spectra alone)
            const auto step = context.range.step();
            const auto reference = contextAt(context.range.first + Half<Float>() * step, step, {});
            context.fog = FogContext(
                *fog, context, reference, lights, glows, environmentFluence, environmentPortals, unsampledFog
            );
        }
        return context;
    }

    spectral::Spectrum SceneShader::sampleBackground(
        const Float4& rayDirection, const SpectralContext& spectralContext, const Float spread,
        const bool gathersLight, const Float4& from
    ) const noexcept
    {
        return backgroundShader->sample(
            *this, backgroundQuery(rayDirection, spectralContext, spread, gathersLight, from)
        );
    }

    BackgroundQuery SceneShader::backgroundQuery(
        const Float4& rayDirection, const SpectralContext& spectralContext, const Float spread,
        const bool gathersLight, const Float4& from
    ) const noexcept
    {
        return {rayDirection, spectralContext, spread, gathersLight, zeroW(from * Float4(metersPerUnit))};
    }

    bool SceneShader::mayMeetClouds(const Float4& from, const Float4& to) const noexcept
    {
        return max(y(from), y(to)) * metersPerUnit > cloudsBase;
    }

    bool SceneShader::airShows(
        const Ray& ray, const Float distance, const SpectralContext& spectralContext
    ) const noexcept
    {
        // (first what every ray of a scene without a sky asks, and the shadow rays in airDims)
        return backgroundSky
            && ((distance * metersPerUnit > max(clearDistance, RoomSize) && !spectralContext.heat)
                || mayMeetClouds(ray.origin, ray.origin + ray.direction * Float4(distance)));
    }

    Float SceneShader::withoutRoom(const Ray& ray, const Float distance) const noexcept
    {
        // (none left where the clouds begin, whose air counts from the ray's start on)
        const auto highest = max(y(ray.origin), y(ray.origin) + y(ray.direction) * distance) * metersPerUnit;
        return RoomSize / metersPerUnit * clamp(One<Float>() - highest / cloudsBase, Zero<Float>(), One<Float>());
    }

    AirVeil SceneShader::veilOfAir(
        const Ray& ray, const Float distance, const SpectralContext& spectralContext, const Float spread
    ) const noexcept
    {
        if (mayMeetClouds(ray.origin, ray.origin + ray.direction * Float4(distance)))
        {
            const auto path =
                sky::AirPath(ray.direction, zeroW(ray.origin * Float4(metersPerUnit)), distance * metersPerUnit);
            return spectralContext.heat ? spectralContext.heat->veil(path, spread)
                                        : backgroundClouds->veil(path, spectralContext, spread);
        }
        const auto start = withoutRoom(ray, distance);
        const auto path = sky::AirPath(
            ray.direction, zeroW((ray.origin + ray.direction * Float4(start)) * Float4(metersPerUnit)),
            (distance - start) * metersPerUnit
        );
        return backgroundSky->veil(path, spectralContext);
    }

    // Computes the lighting of a facet in the scene.
    LightShading
    SceneShader::sample(const SceneShaderContainment& containment, const SceneIntersection& intersection) const noexcept
    {
        return sampleLighting(
            containment.incidentRay,
            adaptedVisibilityCutoff(containment.visibilityCutoff, containment.incidentRay.importance),
            containment.roughness, containment.fresnel,
            intersection, containment.areaLightRays, containment.glossyRays, containment.pointLightSamples,
            *containment.shadowCache, *containment.statistics, containment.diffuseRays
        );
    }

    bool SceneShader::airDims(
        const Float4& point, const Float4& direction, const Float distance, const SpectralContext& spectralContext
    ) const noexcept
    {
        if (!backgroundSky)
        {
            return false;
        }
        // (farther than any lamp: a sun, the sky)
        constexpr auto OutsideAir = static_cast<Float>(1e7);
        const auto meters = distance * metersPerUnit;
        return !spectralContext.heat && meters < OutsideAir
            && (meters > max(clearDistance, RoomSize)
                || max(y(point), y(point) + y(direction) * distance) * metersPerUnit > cloudsAlone);
    }

    ARCH_NOINLINE spectral::SpectralVector SceneShader::passedByAir(
        const Float4& point, const Float4& direction, const Float distance, const SpectralContext& spectralContext
    ) const noexcept
    {
        const auto ray = Ray(point, direction);
        const auto start = min(withoutRoom(ray, distance), distance);
        const auto path = sky::AirPath(
            direction, zeroW((point + direction * Float4(start)) * Float4(metersPerUnit)),
            (distance - start) * metersPerUnit
        );
        const auto passed = exp(-spectralContext.air.along(path, path.length()));
        return mayMeetClouds(point, point + direction * Float4(distance))
            ? passed * spectral::SpectralVector(backgroundClouds->getClouds().passesAlong(path))
            : passed;
    }

    spectral::SpectralVector SceneShader::throughAir(
        const SpectralContext& spectralContext, const RayCast& shadowRay, const spectral::SpectralVector& fraction
    ) const noexcept
    {
        ARCH_INLINE_CALLS return throughAir(
            spectralContext, shadowRay.ray.origin, shadowRay.ray.direction, shadowRay.maxDistance, fraction
        );
    }

    spectral::SpectralVector SceneShader::throughAir(
        const SpectralContext& spectralContext, const Float4& point, const Float4& direction, const Float distance,
        const spectral::SpectralVector& fraction
    ) const noexcept
    {
        // (every shadow ray asks: without a sky and fog no more than that)
        return fog || backgroundSky ? leftByAir(spectralContext, point, direction, distance, fraction) : fraction;
    }

    ARCH_NOINLINE spectral::SpectralVector SceneShader::leftByAir(
        const SpectralContext& spectralContext, const Float4& point, const Float4& direction, const Float distance,
        const spectral::SpectralVector& fraction
    ) const noexcept
    {
        // (none for blocked rays: a quarter of them in the Halloween scene)
        const auto dims = airDims(point, direction, distance, spectralContext);
        if (!(fog || dims) || !anyTrue(fraction > Zero<spectral::SpectralVector>()))
        {
            return fraction;
        }
        const auto passed =
            fog ? fraction * spectral::SpectralVector(fog->transmittance(Ray(point, direction), distance)) : fraction;
        return dims ? passed * passedByAir(point, direction, distance, spectralContext) : passed;
    }

    spectral::SpectralVector SceneShader::litFractionInAir(
        const Float4& point, const Float4& direction, const Float distance, const Float4::VectorBoolType& cullingMask,
        const ASizeT lightIndex, const SpectralContext& spectralContext,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics
    ) const noexcept
    {
#ifdef DISABLE_SHADOWING
        return One<spectral::SpectralVector>();
#else
        auto air = SceneIntersection();
        air.vertex = blend<false, false, false, true>(point, One<Float4>());
        // ending just before the light, whose emitter would hide it (as the surfaces' shadow rays do)
        const auto shadowRay = RayCast(
            Ray(air.vertex, direction), cullingMask, Zero<Size2>(), distance - distance * static_cast<Float>(1e-3)
        );
        // (the light that glass focuses into the air isn't traced: the fog takes it straight, as without photons)
        return computeLitAreaFraction(shadowRay, air, lightIndex, spectralContext, shadowCache, statistics, true);
#endif
    }

    spectral::SpectralVector SceneShader::straightLight(
        const SceneIntersection& from, const Float4& direction, const Float distance, const ASizeT lightIndex,
        const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics
    ) const noexcept
    {
        // whatever is in the way, front or back: a photon's start may lie inside an object or behind a wall
        const auto ray = RayCast(
            Ray(from.vertex, direction), cullingOrientationToMask(Zero<Int>()),
            Size2(reinterpret_cast<ASizeT>(from.object), reinterpret_cast<ASizeT>(from.node)),
            distance - distance * static_cast<Float>(1e-3)
        );
        auto nearest = from;
        statistics.shadowRays += One<ASizeT>();
        if (outOfReach(ray, findAnyIntersection(ray, &from, nearest)))
        {
            statistics.missedShadowRays += One<ASizeT>();
            return throughAir(spectralContext, ray, One<spectral::SpectralVector>());
        }
        if (!transmissiveShader(nearest))
        {
            return Zero<spectral::SpectralVector>();
        }
        nearest = from;
        if (!outOfReach(ray, findNearestIntersection(ray, &from, nearest))
            && dot3(nearest.surfaceNormal, direction) > Zero<Float>())
        {
            return Zero<spectral::SpectralVector>();
        }
        auto shadowRay = ray;
        shadowRay.cullingMask = cullingOrientationToMask(-One<Int>());
        return throughAir(
            spectralContext, shadowRay,
            transmitShadowRay(shadowRay, from, lightIndex, spectralContext, shadowCache, false)
        );
    }

    ARCH_NOINLINE void SceneShader::addCaustics(
        const SpectralContext& spectralContext, const SceneIntersection& intersection, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const bool coarse, const Float weight, LightShading& lighting
    ) noexcept
    {
        const auto caustic = spectralContext.caustics->lightAt(
            spectralContext, intersection.vertex, intersection.smoothedNormal, coarse
        );
        if (!(caustic.cosine > Zero<Float>()))
        {
            return;
        }
        lighting.diffuse += caustic.irradiance * weight * diffuseShare(fresnel, roughness, caustic.cosine);
    }

    spectral::SpectralVector
    SceneShader::colourShare(const Float4& color, const SpectralContext& spectralContext) noexcept
    {
        return goboShare(true, color, spectralContext);
    }

    spectral::SpectralVector SceneShader::computeLitAreaFraction(
        const RayCast& shadowRay, const SceneIntersection& intersection, const ASizeT lightIndex,
        const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics, const bool passesBent
    ) const noexcept
    {
        SceneIntersection shadowNearest = intersection;

        // Shadow caching: test last known occluding object second. It hits in few of its tries (3 to 16 %), but
        // rendering without it, or dropping an entry that misses, measured 1 to 3 % slower
        // (.backlog/DONE/rendering-image-tiles.md)
        if (const auto lastShadowedByObject = shadowCache[lightIndex].lastShadowedByObject)
        {
            statistics.objectShadowRays += One<ASizeT>();
            // (the object's own test doesn't name it, the scene's does)
            shadowNearest.object = lastShadowedByObject;
            const auto hit = !outOfReach(
                shadowRay, lastShadowedByObject->findAnyIntersection(shadowRay, &intersection, shadowNearest)
            );
            // only opaque hits get an object in here, but it may have transmissive parts too (a window's frame and
            // pane)
            if (hit && !transmissiveShader(shadowNearest))
            {
                // Update shadow caching info, maybe intersection node changed
                shadowCache[lightIndex] = PerLightShadowCache(*shadowNearest.node, *lastShadowedByObject);
                return Zero<spectral::SpectralVector>();
            }
            statistics.objectMissedShadowRays += static_cast<ASizeT>(!hit);

            // shadow test failed for cached hint for shadowing object, reset info of intersection
            shadowNearest.node = intersection.node;
            shadowNearest.object = intersection.object;
        }

        // shadow-caching fallback: test whole scene to find occlusions
        statistics.shadowRays += One<ASizeT>();
        if (!outOfReach(shadowRay, findAnyIntersection(shadowRay, &intersection, shadowNearest)))
        {
            // any hit may be transmissive, with an opaque occluder behind it
            if (transmissiveShader(shadowNearest))
            {
                // (the photons are the lights': an environment's shadow rays, in the slot after theirs, pass)
                return transmitShadowRay(
                    shadowRay, intersection, lightIndex, spectralContext, shadowCache,
                    passesBent || !spectralContext.caustics || lightIndex >= lights.size()
                );
            }

            // update shadow caching info: only opaque occluders block the light for sure
            shadowCache[lightIndex] = PerLightShadowCache(*shadowNearest.node, *shadowNearest.object);
            return Zero<spectral::SpectralVector>();
        }
        statistics.missedShadowRays += One<ASizeT>();

        return One<spectral::SpectralVector>();
    }

    spectral::SpectralVector SceneShader::computeLitSphereFraction(
        RayCast shadowRay, const SceneIntersection& intersection, const ASizeT lightIndex, const LightInfo& light,
        const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics
    ) const noexcept
    {
        // ending just before the sphere, the ray can't hit the light's own emissive sphere
        const auto toCenter = SphereLightCap(light, intersection.vertex).centerPoint();
        const auto distance = length3(toCenter);
        shadowRay.ray.setDirection(toCenter / distance);
        shadowRay.maxDistance = distance - light.radius * static_cast<Float>(1e-3);

        // where the horizon cuts the sphere, the ray goes to the middle of the part above it: halfway between the
        // horizon and the sphere's top, in the plane of the normal and the center
        // (the distance, the sines and the half angle's terms are the same in every lane)
        const auto toCenterDirection = light.position - intersection.vertex;
        const auto centerDistance = length3v(toCenterDirection);
        const auto direction = toCenterDirection / centerDistance;
        const auto& normal = intersection.surfaceNormal;
        const auto sinSigma = min(Float4(light.radius) / centerDistance, One<Float4>());
        if (const auto sinElevation = dot3v(direction, normal); anyTrue(sinElevation < sinSigma))
        {
            // the elevation of the middle is half the sum of the center's and the angular radius
            const auto middle = halfAngleSum(blend<false, true, false, true>(
                clamp(sinElevation, NegativeOne<Float4>(), One<Float4>()), sinSigma
            ));
            const auto tangent = normalize3(direction - normal * sinElevation);
            shadowRay.ray.setDirection(tangent * xxxx(middle) + normal * yyyy(middle));
            shadowRay.maxDistance = x(centerDistance) - light.radius * (One<Float>() + static_cast<Float>(1e-3));
        }
        return throughAir(
            spectralContext, shadowRay,
            computeLitAreaFraction(shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics)
        );
    }

    spectral::SpectralVector SceneShader::computeLitConeFraction(
        RayCast shadowRay, const Raytrace& incidentRay, const SceneIntersection& intersection, const ASizeT lightIndex,
        const LightInfo& light, const ASizeT maxSamples, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics
    ) const noexcept
    {
        constexpr UInt_32 SeedOffset = 0x1000u;

        const auto samples = areaLightSamples(maxSamples, incidentRay.visibilityIndex);
        const auto seed = deriveSeed(incidentRay.strataSeed, SeedOffset + static_cast<UInt_32>(lightIndex));
        const auto sequenceOffset = sequenceOffset2D(seed);

        // the frame around the direction to the light as the rows of a matrix (local * frame takes a direction out)
        const auto frame = tangentFrame(light.direction);
        const auto cosMax = Float8(light.angularRadiusCosine());

        auto fraction = Zero<spectral::SpectralVector>();
        // the directions 8 at a time in SIMD lanes, with their cosines to the surface normal; the rays one by one
        Float3x8 directions;
        auto above = Zero<Int_32>();
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                // uniform in solid angle: the cosine from 1 to that of the cone's radius
                Float8 xiX, xiY;
                sequencePoints2D(sequenceOffset, stratifiedIndex(incidentRay.stratum, samples, sample), xiX, xiY);
                const auto cosTheta = mix(One<Float8>(), cosMax, xiX);
                const auto sinTheta = sqrt(max(Zero<Float8>(), negativeMultiplyAdd(cosTheta, cosTheta, One<Float8>())));
                Float8 sinPhi, cosPhi;
                sincos(xiY * (Two<Float8>() * Pi<Float8>()), sinPhi, cosPhi);
                const auto coneDirections = Float3x8(cosPhi * sinTheta, sinPhi * sinTheta, cosTheta) * frame;
                directions = coneDirections;
                above = static_cast<Int_32>(isNegative(
                    dot(coneDirections, convert<Float3>(intersection.surfaceNormal)) > Zero<Float8>()
                ));
            }
            // a direction below the surface is shadowed by it
            if ((above & (One<Int_32>() << lane)) == Zero<Int_32>())
            {
                continue;
            }
            shadowRay.ray.setDirection(convert<Float4>(aos(directions, lane)));
            fraction += throughAir(
                *incidentRay.spectralContext, shadowRay,
                computeLitAreaFraction(
                    shadowRay, intersection, lightIndex, *incidentRay.spectralContext, shadowCache, statistics
                )
            );
        }
        return fraction * spectral::SpectralVector(One<Float>() / static_cast<Float>(samples));
    }

    void SceneShader::sampleSphereLight(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const spectral::SpectralVector& compensation, const ASizeT lightIndex,
        const LightInfo& light, const ASizeT maxSamples, const ASizeT firstSamples, const ASizeT glossyRays,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        constexpr UInt_32 SeedOffset = 0x1000u;

        const auto& spectralContext = *incidentRay.spectralContext;
        // the unshadowed irradiance, by the exact form factor also where the horizon cuts the sphere
        const auto incidence = pointLightIncidence(light, intersection, adaptedVisibilityCutoff);
        if (!incidence.lit)
        {
            return;
        }

        // the highlight of a rough surface; a mirror reflects the light's emissive sphere instead
        const auto glossy = fresnel.reflects() && roughness > brdf::MirrorRoughness;
        const auto N = intersection.smoothedNormal;

#ifndef DISABLE_SHADOWING
        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            Zero<Float>()
        );
#endif

        const auto cap = SphereLightCap(light, intersection.vertex);
        const auto samples = areaLightSamples(maxSamples, incidentRay.visibilityIndex);
        const auto seed = deriveSeed(incidentRay.strataSeed, SeedOffset + static_cast<UInt_32>(lightIndex));
        const auto sequenceOffset = sequenceOffset2D(seed);

        // the rays weighed by the irradiance from their points, the cosine per density (ratio estimator, Heitz et al.
        // 2018): the lit share of the irradiance, and of what the specular lobe leaves for the diffuse base; points
        // below the horizon don't light
        auto lit = Zero<spectral::SpectralVector>();
        auto coupledLit = Zero<spectral::SpectralVector>();
        auto weights = Zero<Float>();
        auto highlight = Zero<spectral::SpectralVector>();
        // the samples 8 at a time: the cap's points, their directions, cosines and densities and the highlight's BRDF
        // terms in SIMD lanes; the shadow rays one by one
        Float3x8 directions;
        Float8 distances;
        Float8 NoLs;
        brdf::SpecularFresnel::AlbedoTerms diffuseTerms;
        Float8 lightPdfs;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 highlightWeights;
        // the lanes above the horizon that the cap's density covers, as bits
        auto sampled = Zero<Int_32>();
        // the rays taken: all, or the first ones where they agree (firstSamples) and give no highlight, whose BRDF
        // varies over the light's points
        auto agreement = ShadowAgreement();
        auto taken = samples;
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            if (sample == firstSamples && sample > Zero<ASizeT>() && !glossy && agreement.unanimous())
            {
                taken = sample;
                break;
            }
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                Float8 xiX, xiY;
                sequencePoints2D(sequenceOffset, stratifiedIndex(incidentRay.stratum, samples, sample), xiX, xiY);
                const auto toSamples = cap.samplePoints(xiX, xiY);
                const auto sampleDistances = vectorization::sqrt(dot(toSamples, toSamples));
                const auto sampleDirections = toSamples / sampleDistances;
                const auto sampleNoL = dot(sampleDirections, convert<Float3>(N));
                const auto samplePdfs = cap.solidAnglePdf(toSamples);
                directions = sampleDirections;
                distances = sampleDistances;
                NoLs = sampleNoL;
                diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                lightPdfs = samplePdfs;
                sampled = static_cast<Int_32>(isNegative((sampleNoL > Zero<Float8>()) & (samplePdfs > Zero<Float8>())));
                if (glossy)
                {
                    // the BRDF towards the points (without its Fresnel term) times the cosine per density of their
                    // directions, weighed against the glossy rays
                    const auto DG = lobe.value(sampleDirections, Zero<Float>());
                    const auto misWeights =
                        glossyRays > Zero<ASizeT>()
                            ? powerHeuristic(
                                static_cast<Float>(samples), samplePdfs, static_cast<Float>(glossyRays),
                                glossyRayPdf(
                                    intersection, lobe, sampleDirections, sampleNoL,
                                    dot(sampleDirections, convert<Float3>(intersection.surfaceNormal))
                                )
                            )
                            : One<Float8>();
                    fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(sampleDirections));
                    highlightWeights = DG * sampleNoL * misWeights / samplePdfs;
                }
            }
            const auto distance = distances[lane];
            const auto NoL = NoLs[lane];
            const auto lightPdf = lightPdfs[lane];
            if ((sampled & (One<Int_32>() << lane)) == Zero<Int_32>())
            {
                continue;
            }
#ifdef DISABLE_SHADOWING
            const auto sampleFraction = One<spectral::SpectralVector>();
#else
            // ending just before the sphere, the ray can't hit the light's own emissive sphere
            shadowRay.ray.setDirection(convert<Float4>(aos(directions, lane)));
            shadowRay.maxDistance = distance - light.radius * static_cast<Float>(1e-3);
            auto sampleFraction = computeLitAreaFraction(
                shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics
            );
#endif
            agreement.add(sampleFraction);
#ifndef DISABLE_SHADOWING
            ARCH_INLINE_CALLS sampleFraction = throughAir(spectralContext, shadowRay, sampleFraction);
#endif
            const auto irradianceWeight = NoL / lightPdf;
            const auto litWeight = sampleFraction * spectral::SpectralVector(irradianceWeight);
            lit += litWeight;
            coupledLit += litWeight * diffuseShareOf(fresnel, diffuseTerms, lane);
            weights += irradianceWeight;

            if (!glossy || !(spectral::spectralMax(sampleFraction) > Zero<Float>()))
            {
                continue;
            }
            highlight += sampleFraction * fresnel.reflectanceOf(fresnelTerms[lane])
                * spectral::SpectralVector(highlightWeights[lane]);
        }
        const auto& emittance = spectralContext.lightEmittance[lightIndex];
        // the highlight stays even where the cutoff drops the diffuse light: the glossy rays left this light's share
        // to it (lightPointDensity)
        if (glossy)
        {
            // with the multiple scattering between the microfacets compensated
            const auto radianceScale = sphereLightRadianceScale(light);
            lighting.specular += emittance * (highlight * compensation
                * spectral::SpectralVector(radianceScale / static_cast<Float>(taken)));
        }

        if (!(weights > Zero<Float>()))
        {
            return;
        }
        const auto perWeight = spectral::SpectralVector(One<Float>() / weights);
        if (const auto litAreaFraction = lit * perWeight;
            spectral::spectralMax(litAreaFraction) < x(adaptedVisibilityCutoff))
        {
            return;
        }
        const auto intensity = coupledLit * perWeight * Float8(incidence.attenuatedDiffuseIntensity);
        lighting.diffuse += emittance * intensity;
    }

    bool SceneShader::findOpaqueInside(
        const RayCast& chord, const SceneIntersection& entry, const Float4& aroundEta,
        const SpectralContext& spectralContext, const bool passesBent, SceneIntersection& occluder,
        spectral::SpectralVector& passing, Float& innerDistance
    ) const noexcept
    {
        constexpr ASizeT MaxObjects = 8;
        passing = One<spectral::SpectralVector>();
        innerDistance = Zero<Float>();
        occluder = entry;
        if (outOfReach(chord, findAnyIntersection(chord, &entry, occluder)))
        {
            return false;
        }
        // the any hit may be transmissive with something opaque before or behind it: then one after the other
        if (!transmissiveShader(occluder))
        {
            return true;
        }
        const auto& direction = chord.ray.direction;
        const auto insideCulling = cullingOrientationToMask(One<Int>());
        auto ray = chord;
        auto origin = entry;
        // how far along the chord the hits lie, and up to where it is inside a transmissive thing already
        auto travelled = Zero<Float>();
        auto coveredUntil = Zero<Float>();
        for (auto object = Zero<ASizeT>();; ++object)
        {
            occluder = origin;
            const auto distance = findNearestIntersection(ray, &origin, occluder);
            if (object == MaxObjects || outOfReach(ray, distance))
            {
                return false;
            }
            const auto* const shader = transmissiveShader(occluder);
            if (!shader)
            {
                return true;
            }
            travelled += distance;
            const auto rest = ray.maxDistance - distance;
            // Its part of the chord is its medium's, not that of the object around: what its two surfaces let pass,
            // by its index against that object's, and what it absorbs between them. (One within another in there
            // counts as that one's medium.)
            if (!(travelled < coveredUntil))
            {
                shader->bendNormal(occluder, direction);
                const auto eta =
                    RefractionIndices::refractionEta(y(aroundEta), y(shader->sampleRefractionEta(occluder)));
                passing *= interfaceTransmission(*shader, occluder, eta, spectralContext, occluder.smoothedNdotI);
                if (occluder.object->isFilled())
                {
                    const auto through = RayCast(
                        Ray(occluder.vertex, direction), insideCulling,
                        Size2(reinterpret_cast<ASizeT>(occluder.object), reinterpret_cast<ASizeT>(occluder.node)),
                        rest
                    );
                    auto exit = occluder;
                    const auto innerChord = occluder.object->findNearestIntersection(through, &occluder, exit);
                    const auto inside = min(innerChord, rest);
                    passing *= beerLambertTransmittance(
                        spectral::SpectralVector(inside), shader->absorptionLengthsAt(occluder, spectralContext).data
                    );
                    if (!outOfReach(through, innerChord))
                    {
                        shader->bendNormal(exit, direction);
                        // the photons bring what it sends elsewhere, as for an object in air
                        if (!passesBent && bendsLight(occluder.smoothedNormal, exit.smoothedNormal, eta))
                        {
                            passing = Zero<spectral::SpectralVector>();
                        }
                        passing *= interfaceTransmission(
                            *shader, exit, eta, spectralContext, dot3v(exit.smoothedNormal, direction)
                        );
                    }
                    innerDistance += inside;
                    coveredUntil = travelled + inside;
                }
            }
            ray = RayCast(
                Ray(occluder.vertex, direction), ray.cullingMask,
                Size2(reinterpret_cast<ASizeT>(occluder.object), reinterpret_cast<ASizeT>(occluder.node)), rest
            );
            origin = occluder;
        }
    }

    spectral::SpectralVector SceneShader::transmitShadowRay(
        const RayCast& shadowRay, const SceneIntersection& intersection, const ASizeT lightIndex,
        const SpectralContext& spectralContext, PerLightShadowCache::ShadowCacheType& shadowCache,
        const bool passesBent
    ) const noexcept
    {
        constexpr ASizeT MaxObjects = 8;
        const auto& direction = shadowRay.ray.direction;
        const auto insideCulling = frontfaceCulled(shadowRay)
            ? shadowRay.cullingMask
            : cullingOrientationToMask(-cullingOrientation(shadowRay));
        // behind an object, the next one is entered through a front face: culling the back faces also keeps the ray
        // from finding the exit it starts at
        const auto outsideCulling = cullingOrientationToMask(-One<Int>());

        auto fraction = One<spectral::SpectralVector>();
        // There is no fog inside the objects, but what throughAir takes for the whole way counts it there too: the
        // light gets back what that takes too much, the fog's part between the objects per that of the whole way
        auto passed = One<Float>();
        const auto passAir = [this, &passed](const Ray& way, const Float distance)
        {
            if (fog)
            {
                passed *= fog->transmittance(way, distance);
            }
        };
        const auto arrived = [this, &passed, &fraction, &shadowRay]
        {
            const auto whole = fog ? fog->transmittance(shadowRay.ray, shadowRay.maxDistance) : Zero<Float>();
            return whole > Zero<Float>() ? fraction * spectral::SpectralVector(passed / whole) : fraction;
        };
        auto ray = shadowRay;
        auto origin = intersection;
        for (auto object = Zero<ASizeT>(); object < MaxObjects; ++object)
        {
            auto entry = origin;
            const auto entryDistance = findNearestIntersection(ray, &origin, entry);
            if (outOfReach(ray, entryDistance))
            {
                passAir(ray.ray, ray.maxDistance);
                return arrived();
            }

            const auto* shader = transmissiveShader(entry);
            if (!shader)
            {
                shadowCache[lightIndex] = PerLightShadowCache(*entry.node, *entry.object);
                return Zero<spectral::SpectralVector>();
            }
            const auto absorptionLengths = shader->absorptionLengthsAt(entry, spectralContext).data;
            if (dot3(entry.surfaceNormal, direction) > Zero<Float>() && entry.object->isFilled())
            {
                // The point lies inside the object, on the ground of a pond, and the light comes straight through its
                // surface: no photon lands in there. Waves gather it to a net, for the rest they are as still water
                const auto netted = spectralContext.causticNets && spectralContext.causticNets->has(entry.node);
                if (!netted)
                {
                    shader->bendNormal(entry, direction);
                }
                const auto through =
                    beerLambertTransmittance(spectral::SpectralVector(entryDistance), absorptionLengths)
                    * interfaceTransmission(
                        *shader, entry, shader->sampleRefractionEta(entry), spectralContext,
                        dot3v(entry.smoothedNormal, direction)
                    );
                // (water that lets none of the light through needs no net of it: a dark lake's under a low sun took
                // 50000 patches of waves, 4.9 GB, and 20 s of a preview of 2194 x 1163 pixels, for nothing to see)
                if (netted && anyTrue(through > Epsilon<spectral::SpectralVector>()))
                {
                    fraction *= spectral::SpectralVector(spectralContext.causticNets->at(
                        entry.node, lightIndex, intersection.vertex, intersection.width
                    ));
                }
                fraction *= through;
                ray = RayCast(
                    Ray(entry.vertex, direction), outsideCulling,
                    Size2(reinterpret_cast<ASizeT>(entry.object), reinterpret_cast<ASizeT>(entry.node)),
                    ray.maxDistance - entryDistance
                );
                origin = entry;
                continue;
            }
            passAir(ray.ray, entryDistance);
            shader->bendNormal(entry, direction);
            const auto eta = shader->sampleRefractionEta(entry);
            fraction *= interfaceTransmission(*shader, entry, eta, spectralContext, entry.smoothedNdotI);

            // the exit through the same object, seen from inside
            const auto inside = RayCast(
                Ray(entry.vertex, direction), insideCulling,
                Size2(reinterpret_cast<ASizeT>(entry.object), reinterpret_cast<ASizeT>(entry.node)),
                ray.maxDistance - entryDistance
            );
            auto exit = entry;
            const auto chord = entry.object->findNearestIntersection(inside, &entry, exit);
            const auto leaves = !outOfReach(inside, chord);
            if (leaves)
            {
                shader->bendNormal(exit, direction);
            }
            if (leaves && !passesBent && bendsLight(entry.smoothedNormal, exit.smoothedNormal, eta))
            {
                // the photons bring what it sends elsewhere
                return Zero<spectral::SpectralVector>();
            }
            // what lies inside the object (a stone in a pond), or behind a surface without an exit (a disc as a pane)
            auto way = inside;
            way.cullingMask = outsideCulling;
            way.maxDistance = min(chord, inside.maxDistance);
            auto passingInside = One<spectral::SpectralVector>();
            auto innerDistance = Zero<Float>();
            if (auto occluder = SceneIntersection();
                findOpaqueInside(way, entry, eta, spectralContext, passesBent, occluder, passingInside, innerDistance))
            {
                shadowCache[lightIndex] = PerLightShadowCache(*occluder.node, *occluder.object);
                return Zero<spectral::SpectralVector>();
            }
            fraction *= beerLambertTransmittance(
                spectral::SpectralVector(way.maxDistance - innerDistance), absorptionLengths
            );
            // (a branch: few objects have transmissive ones inside)
            if (innerDistance > Zero<Float>())
            {
                fraction *= passingInside;
            }
            if (!leaves)
            {
                // the light is inside the object
                return arrived();
            }
            fraction *= interfaceTransmission(
                *shader, exit, shader->sampleRefractionEta(exit), spectralContext, dot3v(exit.smoothedNormal, direction)
            );

            // continue behind the object
            ray = RayCast(
                Ray(exit.vertex, direction), outsideCulling,
                Size2(reinterpret_cast<ASizeT>(exit.object), reinterpret_cast<ASizeT>(exit.node)),
                inside.maxDistance - chord
            );
            origin = exit;
        }

        // too many objects to pass
        return Zero<spectral::SpectralVector>();
    }

    LightShading SceneShader::sampleLighting(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
        const Float roughness, const brdf::SpecularFresnel& fresnel,
        const SceneIntersection& intersection, const ASizeT areaLightRays, const ASizeT glossyRays,
        const ASizeT pointLightSamples, PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics,
        const ASizeT diffuseRays, const ASizeT areaLightFirstRays
    ) const noexcept
    {
        // without a specular lobe no highlight is asked of it
        if (!fresnel.reflects())
        {
            return sampleLighting(
                incidentRay, adaptedVisibilityCutoff, LambertLobe(intersection.smoothedNormal), roughness, fresnel,
                intersection, areaLightRays, glossyRays, pointLightSamples, shadowCache, statistics, diffuseRays,
                areaLightFirstRays
            );
        }
        return sampleLighting(
            incidentRay, adaptedVisibilityCutoff,
            GGXReflectionLobe(intersection.smoothedNormal, -incidentRay.rayCast.ray.direction, roughness), roughness,
            fresnel, intersection, areaLightRays, glossyRays, pointLightSamples, shadowCache, statistics, diffuseRays,
            areaLightFirstRays
        );
    }

    LightShading SceneShader::sampleLighting(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Lobe& lobe,
        const Float roughness, const brdf::SpecularFresnel& fresnel,
        const SceneIntersection& intersection, const ASizeT areaLightRays, const ASizeT glossyRays,
        const ASizeT pointLightSamples, PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics,
        const ASizeT diffuseRays, const ASizeT areaLightFirstRays
    ) const noexcept
    {
        // the picks among the point lights take the incident ray's seed with this value (the Raytracer derives its
        // secondary rays' seeds from 0 to 0x8fff)
        constexpr UInt_32 PointLightPicksSeed = 0xc000u;

        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            Zero<Float>()
        );

        const auto& spectralContext = *incidentRay.spectralContext;
        // area lights with shadow rays of their own sample their light themselves
        const auto sampledArea = [areaLightRays](const LightInfo& light)
        {
            return light.isBox() || isAreaSpot(light)
                || (light.radius > Zero<Float>() && areaLightRays > Zero<ASizeT>());
        };
        // a sky's sun where the light of its time is looked for elsewhere (SpectralContext::skyCourse)
        const auto withoutSun = [&spectralContext](const LightInfo& light)
        {
            return spectralContext.skyCourse && light.ofSky;
        };
        // the lights that the picks are among: those that go one by one through addPointLight
        const auto isPicked = [&sampledArea, &withoutSun](const LightInfo& light)
        {
            return !(sampledArea(light) || light.isShape() || light.isForm() || isPatchLight(light)
                || withoutSun(light));
        };
        // a point light's share of the picks: its unshadowed diffuse light
        const auto pickWeight = [&spectralContext](const PointLightIncidence& incidence, const ASizeT lightIndex)
        {
            return x(incidence.attenuatedDiffuseIntensity)
                * horizontalSum(spectralContext.lightEmittance[lightIndex].data);
        };

        // the ambient light, of the diffuse base under a specular lobe what it leaves of light from all directions. A
        // branch: most scenes have none, and the lobe's average costs each hit a table lookup, under a film eight of
        // its reflectances (a tenth of the time of a scene whose glass is all under films)
        const auto ambientShare = fresnel.reflects() && spectral::spectralMax(spectralContext.ambient) > Zero<Float>()
                                      ? One<spectral::SpectralVector>() - fresnel.averageAlbedo(roughness)
                                      : One<spectral::SpectralVector>();
        auto lighting = LightShading(spectralContext.ambient * ambientShare);
        // Seen from inside its object, a surface gets no light from outside: the object is in its way, and no shadow
        // ray would find that (it starts where it leaves the object).
        if (dot3(intersection.surfaceNormal, incidentRay.rayCast.ray.direction) > Zero<Float>())
        {
            return lighting;
        }

        // With more point lights than pointLightSamples, that many picks among them: systematic sampling of their
        // weights (picks at the offset and every stride after it along their running sum, one random offset per
        // intersection). A picked light gets its picks per their expected number as its weight; one whose weight
        // exceeds the stride is always picked. A stride of 0 takes every light. The weights of the plain point lights
        // come 8 lights at a time in SIMD lanes (PointLightLanes), in both passes over the lights.
        const auto& lightLanes = spectralContext.pointLights;
        // A spot lights nothing of its own luminaire (its opening and housing): its light leaves through the opening
        // only, and the opening's back, in the shutter's plane, faces the emitter. The light whose glowing object the
        // intersection lies on, or none: every object a ray hits is its shader (a checked cast and a search over the
        // lights for the light's index took 0.8 to 1.8 % of the spot scenes' renders).
        assert(!intersection.object || dynamic_cast<const ObjectShader*>(intersection.object));
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        const auto* const ownShader = static_cast<const ObjectShader*>(intersection.object);
        const auto* const ownLight = ownShader ? ownShader->getEmittedLight() : nullptr;
        // the lane of the lights from firstLight that holds the intersection's own spot, as a bit
        const auto ownSpotLane = [&](const ASizeT firstLight)
        {
            auto spots = ownLight ? lightLanes.spotLanes(firstLight) : Zero<UInt_32>();
            for (; spots != Zero<UInt_32>(); spots &= spots - One<UInt_32>())
            {
                const auto lane = static_cast<UInt_32>(std::countr_zero(spots));
                if (lights[firstLight + lane].get() == ownLight)
                {
                    return One<UInt_32>() << lane;
                }
            }
            return Zero<UInt_32>();
        };
        // Where the point lights are many, a tree over them picks instead (PointLightTree: no pass over all of them
        // per hit): the lights it doesn't hold are all taken, its own after them
        const auto& lightTree = spectralContext.pointLightTree;
        const auto byTree = pointLightSamples > Zero<ASizeT>() && lightTree.size() > pointLightSamples;
        Float8 laneWeights;
        auto lanesLit = Zero<UInt_32>();
        auto pickStride = Zero<Float>();
        // (the pass over the lights only where there may be more of them than picks: how many is the frame's)
        if (pointLightSamples > Zero<ASizeT>() && !byTree
            && lightLanes.pointLightCount(areaLightRays == Zero<ASizeT>()) > pointLightSamples)
        {
            auto pointLights = Zero<ASizeT>();
            auto weightSum = Zero<Float>();
            for (auto lightIndex = Zero<ASizeT>(); lightIndex < lights.size(); ++lightIndex)
            {
                const auto lane = lightIndex % PointLightLanes::BlockSize;
                if (lane == Zero<ASizeT>() && lightLanes.anyPlain(lightIndex))
                {
                    lanesLit = lightLanes.pickWeights(lightIndex, intersection, adaptedVisibilityCutoff, laneWeights)
                        & ~ownSpotLane(lightIndex);
                }
                if (lightLanes.isPlain(lightIndex))
                {
                    ++pointLights;
                    if ((lanesLit >> lane) & One<UInt_32>())
                    {
                        weightSum += laneWeights[lane];
                    }
                    continue;
                }
                const LightInfo& light = *lights[lightIndex];
                if (!isPicked(light))
                {
                    continue;
                }
                ++pointLights;
                if (const auto incidence = pointLightIncidence(light, intersection, adaptedVisibilityCutoff);
                    incidence.lit)
                {
                    weightSum += pickWeight(incidence, lightIndex);
                }
            }
            if (pointLights > pointLightSamples)
            {
                pickStride = weightSum / static_cast<Float>(pointLightSamples);
            }
        }
        const auto pickOffset =
            pickStride > Zero<Float>() || byTree
                ? x(sequencePoint2D(deriveSeed(incidentRay.seed, PointLightPicksSeed), Zero<ASizeT>()))
                : Zero<Float>();
        auto runningWeight = Zero<Float>();
        auto nextPick = Zero<ASizeT>();

        const auto picking = pickStride > Zero<Float>();
        // the plain point lights' incidence and the terms of their highlights 8 lights at a time in SIMD lanes; their
        // shadow rays one by one
        const auto reflects = fresnel.reflects();
        const auto V = convert<Float3>(-incidentRay.rayCast.ray.direction);
        const auto N = convert<Float3>(intersection.smoothedNormal);
        const auto NoV = max(dot(N, V), Zero<Float>());
        Float3 laneDirections[PointLightLanes::BlockSize];
        PointLightLanes::Incidence incidences;
        Float8 laneValues;
        brdf::SpecularFresnel::AngularTerms laneFresnelTerms;
        // the compensation of the multiple scattering between the microfacets, the same for every light
        const auto compensation =
            reflects ? fresnel.multipleScattering(NoV, roughness) : One<spectral::SpectralVector>();
        // and for the highlights of the lights that take shadow rays, which a mirror leaves to their emitters
        const auto areaCompensation =
            roughness > brdf::MirrorRoughness ? compensation : One<spectral::SpectralVector>();
        const auto lightSteps = byTree ? lightTree.others().size() : lights.size();
        auto laneBlock = lights.size();
        for (auto lightStep = Zero<ASizeT>(); lightStep < lightSteps; ++lightStep)
        {
            const auto lightIndex = byTree ? static_cast<ASizeT>(lightTree.others()[lightStep]) : lightStep;
            const auto lane = lightIndex % PointLightLanes::BlockSize;
            if (lightIndex / PointLightLanes::BlockSize != laneBlock)
            {
                laneBlock = lightIndex / PointLightLanes::BlockSize;
                const auto firstLight = lightIndex - lane;
                lanesLit = Zero<UInt_32>();
                if (lightLanes.anyPlain(firstLight))
                {
                    lightLanes.incidence(firstLight, intersection, adaptedVisibilityCutoff, incidences);
                    lanesLit = incidences.lit & ~ownSpotLane(firstLight);
                    store(incidences.directions, laneDirections);
                    if (reflects && lanesLit != Zero<UInt_32>())
                    {
                        laneValues = lobe.value(incidences.directions, Zero<Float>());
                        laneFresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(incidences.directions));
                    }
                }
            }
            const LightInfo& light = *lights[lightIndex];
            if (withoutSun(light))
            {
                continue;
            }
            // the light's center and its attenuation don't describe a box light up close
            if (light.isBox())
            {
                sampleBoxLight(
                    incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection,
                    areaCompensation, lightIndex,
                    light,
                    areaLightRays, areaLightFirstRays, glossyRays, shadowCache, statistics, lighting
                );
                continue;
            }
            // a disc, tube or form light by its outline or its surface
            if (light.isShape() || light.isForm())
            {
                const auto weight = shapeLightWeight(
                    incidentRay, intersection, lightIndex, light, shadowRay, shadowCache, statistics
                );
                if (weight > Zero<Float>())
                {
                    LightShading shapeLighting;
                    const auto sampleShape =
                        isSurfaceLight(light) ? &SceneShader::sampleSurfaceLight : &SceneShader::samplePatchLight;
                    (this->*sampleShape)(
                        incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection,
                    areaCompensation, lightIndex,
                    light,
                        areaLightRays, areaLightFirstRays, glossyRays, shadowCache, statistics, shapeLighting
                    );
                    lighting.diffuse += shapeLighting.diffuse * spectral::SpectralVector(weight);
                    lighting.specular += shapeLighting.specular * spectral::SpectralVector(weight);
                    // a flat photometric opening seen nearly edge-on: what its radiance leaves out. Only where its
                    // profile sends light there and the hit lies that close to its plane (a ceiling around its
                    // luminaires does); the rest isn't inlined
                    if (light.isPhotometric() && light.isShape()
                        && light.photometric->mayHaveRest(light.position - intersection.vertex))
                    {
                        addOpeningRest(
                            incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection, lightIndex,
                            light, compensation, weight, shadowRay, shadowCache, statistics, lighting
                        );
                    }
                }
                continue;
            }
            // a spot light's emitter of an area: the part of it seen through the shutter (none of its own luminaire)
            if (isPatchLight(light))
            {
                if (&light == ownLight)
                {
                    continue;
                }
                samplePatchLight(
                    incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection,
                    areaCompensation, lightIndex,
                    light,
                    areaLightRays, areaLightFirstRays, glossyRays, shadowCache, statistics, lighting
                );
                continue;
            }
            // a sphere light with shadow rays gets its highlight from them; without, from its center
            if (sampledArea(light))
            {
                sampleSphereLight(
                    incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection,
                    areaCompensation, lightIndex,
                    light,
                    areaLightRays, areaLightFirstRays, glossyRays, shadowCache, statistics, lighting
                );
                continue;
            }

            // a plain point light's incidence, pick weight and highlight come from the lanes
            const auto inLanes = lightLanes.isPlain(lightIndex);
            auto incidence = PointLightIncidence();
            auto highlight = PointLightHighlight();
            if (inLanes)
            {
                if (!((lanesLit >> lane) & One<UInt_32>()))
                {
                    continue;
                }
                incidence.direction = convert<Float4>(laneDirections[lane]);
                incidence.distance = Float4(incidences.distances[lane]);
                incidence.shadowDistance = Float4(incidences.shadowDistances[lane]);
                incidence.diffuseIntensity = Float4(incidences.diffuseIntensities[lane]);
                incidence.attenuatedDiffuseIntensity = Float4(incidences.attenuatedDiffuseIntensities[lane]);
                incidence.lit = true;
                highlight.value = laneValues[lane];
                highlight.fresnelTerm = laneFresnelTerms[lane];
            }
            else
            {
                incidence = pointLightIncidence(light, intersection, adaptedVisibilityCutoff);
                if (!incidence.lit)
                {
                    continue;
                }
            }
            auto weight = One<Float>();
            if (picking)
            {
                const auto lightWeight = inLanes ? incidences.pickWeights[lane] : pickWeight(incidence, lightIndex);
                runningWeight += lightWeight;
                auto picks = Zero<ASizeT>();
                while (nextPick < pointLightSamples
                    && (static_cast<Float>(nextPick) + pickOffset) * pickStride < runningWeight)
                {
                    ++picks;
                    ++nextPick;
                }
                if (picks == Zero<ASizeT>())
                {
                    continue;
                }
                weight = static_cast<Float>(picks) * pickStride / lightWeight;
            }
            addPointLight(
                incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection, lightIndex,
                    light, incidence,
                inLanes ? &highlight : nullptr, compensation, weight, areaLightRays, shadowRay, shadowCache,
                statistics, lighting
            );
        }

        // the tree's picks: at the offset and every step after it; a light takes its picks per their expected number
        if (byTree)
        {
            const auto step = One<Float>() / static_cast<Float>(pointLightSamples);
            auto descent = PointLightTree::Descent(intersection.vertex, intersection.smoothedNormal);
            auto picked = lightTree.pick(descent, pickOffset * step);
            for (auto pick = One<ASizeT>(), picks = One<ASizeT>(); pick <= pointLightSamples; ++pick)
            {
                const auto next =
                    pick < pointLightSamples
                        ? lightTree.pick(descent, (static_cast<Float>(pick) + pickOffset) * step)
                        : PointLightTree::Pick{lights.size(), Zero<Float>()};
                if (next.light == picked.light)
                {
                    ++picks;
                    continue;
                }
                if (picked.light < lights.size() && picked.share > Zero<Float>())
                {
                    const LightInfo& light = *lights[picked.light];
                    if (const auto incidence = pointLightIncidence(light, intersection, adaptedVisibilityCutoff);
                        incidence.lit)
                    {
                        addPointLight(
                            incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection,
                            picked.light, light, incidence, nullptr, compensation,
                            static_cast<Float>(picks) * step / picked.share, areaLightRays, shadowRay, shadowCache,
                            statistics, lighting
                        );
                    }
                }
                picked = next;
                picks = One<ASizeT>();
            }
        }

        // an environment background lights as a light too
        if (const auto* const environmentShader = environment(); environmentShader && !spectralContext.skyCourse)
        {
            sampleEnvironmentLight(
                *environmentShader, incidentRay, roughness, fresnel, lobe, intersection, areaCompensation,
                areaLightRays, glossyRays, diffuseRays, shadowCache, statistics, lighting
            );
        }

        // what glass and mirrors send here of the lights' light
        if (spectralContext.caustics)
        {
            // The lookups are what caustics cost. Hundreds of diffuse rays add up: one of four of their hits takes
            // them, as much brighter. So do glossy rays and the points where light enters a scattering medium (each has
            // a part of the visibility, and the importance of all): the less one of them counts in the pixel the fewer
            // of them, down to as few. All these and a hit that shows little take them coarser too
            constexpr auto LittleShare = static_cast<Float>(1.0 / 16.0);
            constexpr auto LeastTaken = static_cast<Float>(0.25);
            constexpr auto WholeShare = static_cast<Float>(8);
            constexpr auto Seeds = static_cast<Float>(1u << 24u);
            constexpr UInt_32 CausticSeed = 0xca57u;
            const auto many =
                incidentRay.diffuseBounce || incidentRay.visibilityIndex * Two<Float>() < incidentRay.importance;
            const auto taken = incidentRay.diffuseBounce ? LeastTaken
                : many ? clamp(incidentRay.visibilityIndex * WholeShare, LeastTaken, One<Float>())
                       : One<Float>();
            if (!many || static_cast<Float>(deriveSeed(incidentRay.seed, CausticSeed) >> 8u) < taken * Seeds)
            {
                addCaustics(
                    spectralContext, intersection, roughness, fresnel,
                    many || incidentRay.importance < LittleShare, One<Float>() / taken, lighting
                );
            }
        }

        return lighting;
    }

    const EnvironmentLight* SceneShader::environment() const noexcept
    {
        return backgroundEnvironment;
    }

    void SceneShader::setEnvironmentPortals(const std::span<const EnvironmentPortal> portals)
    {
        portalList.assign(portals.begin(), portals.end());
        buildEnvironmentPortals();
    }

    void SceneShader::buildEnvironmentPortals()
    {
        // The brightness the portals' samples follow is the one the light's other samples of the rest do: the
        // sampler's cells without its peaks (a sun in an image has samples of its own, and a portal's direction
        // among the peaks counts nothing)
        const auto* const environment = backgroundEnvironment;
        environmentPortals =
            environment && !environment->black()
                ? EnvironmentPortals(
                      portalList,
                      [environment](const Float3x8& directions) { return environment->restDensity(directions); }
                  )
                : EnvironmentPortals(portalList);
    }

    const EnvironmentPortals& SceneShader::getEnvironmentPortals() const noexcept
    {
        return environmentPortals;
    }

    Float SceneShader::environmentWeight(
        const ASizeT lightSamples, const Float lightDensity, const ASizeT rays, const Float rayDensity
    ) noexcept
    {
        if (lightSamples == Zero<ASizeT>())
        {
            return Zero<Float>();
        }
        return powerHeuristic(static_cast<Float>(lightSamples), lightDensity, static_cast<Float>(rays), rayDensity);
    }

    void SceneShader::sampleEnvironmentLight(
        const EnvironmentLight& environmentShader, const Raytrace& incidentRay, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const spectral::SpectralVector& compensation, const ASizeT maxSamples,
        const ASizeT glossyRays, const ASizeT diffuseRays, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        constexpr UInt_32 EnvironmentSeed = 0x7000u;
        constexpr UInt_32 PortalSamplesSeed = 0x7100u;
        constexpr UInt_32 PortalSeed = 0x7200u;
        // seen from inside its object, the intersection gets no light from outside
        if (maxSamples == Zero<ASizeT>() || environmentShader.black() || !(x(intersection.smoothedNdotI) < Zero<Float>()))
        {
            return;
        }
        // the shadow cache's slot after the lights' (RaytracerCache has it)
        const auto slot = lights.size();
        assert(slot < shadowCache.size());
        const auto& spectralContext = *incidentRay.spectralContext;
        const auto N = intersection.smoothedNormal;
        const auto glossy = fresnel.reflects() && roughness > brdf::MirrorRoughness;
        // Where a few directions hold a good share of the light (a sun in the image: the sampler's peaks), they take
        // that share of the samples, at least one, and the other directions the rest: by one distribution over all,
        // how many of the samples reach the sun depends on the sample sequence, and its light with it (the Outdoors
        // scene's sunlit ground: 15 times the noise of a directional light's)
        const auto peaked = environmentShader.hasPeaks();
        const auto samples =
            max(areaLightSamples(maxSamples, incidentRay.visibilityIndex), peaked ? Two<ASizeT>() : One<ASizeT>());
        const auto peakShare = peaked ? environmentShader.peakShare() : Zero<Float>();
        const auto peakSamples =
            peaked ? std::clamp(
                         static_cast<ASizeT>(std::lround(static_cast<Float>(samples) * peakShare)), One<ASizeT>(),
                         samples - One<ASizeT>()
                     )
                   : Zero<ASizeT>();
        const auto sequenceOffset = sequenceOffset2D(deriveSeed(incidentRay.strataSeed, EnvironmentSeed));
        // the peaks' irradiance (its luminance) and their cosines, each at the middle of its light
        // (every peak's lane is written before the samples read it)
        EnvironmentSampler::PeakValues peakCosines{Uninitialized{}};
        const auto peakIrradiance =
            peaked ? environmentShader.peakIrradiance(N, intersection.surfaceNormal, peakCosines) : Zero<Float>();

        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            std::numeric_limits<Float>::max()
        );
        // The portals the hit sees take their share of the rest's samples (PortalView: directions through them, the
        // others by the brightness as before), and every sample of the rest counts by the density of that mixture: a
        // room's hits send most of their shadow rays through its windows. The share of a hit's few samples by a
        // number of the ray's seed, so that one sample goes either way as often as the share says. The portals'
        // samples have a sequence of their own, and both parts take their points one after the other over a pixel's
        // sub-samples (as many per sub-sample as the part takes at most): as halves of each sub-sample's points of
        // one sequence, neither half was spread evenly over the pixel (a wall behind a window, 4 x 4 sub-samples:
        // 1.8 % of noise between seeds, now 0.9 %; 5.4 % without the portal)
        const auto portalView =
            environmentPortals.empty() ? PortalView() : PortalView(environmentPortals, intersection.vertex, N);
        const auto portalShare = portalView.share();
        const auto restCount = samples - peakSamples;
        auto portalSamples = Zero<ASizeT>();
        auto leastPortalSamples = Zero<ASizeT>();
        auto mostPortalSamples = Zero<ASizeT>();
        auto portalOffset = Zero<UInt4_32>();
        if (portalShare > Zero<Float>())
        {
            const auto expected = portalShare * static_cast<Float>(restCount);
            const auto whole = std::floor(expected);
            const auto number = static_cast<Float>(deriveSeed(incidentRay.seed, PortalSamplesSeed))
                * static_cast<Float>(0x1p-32);
            leastPortalSamples = std::min(static_cast<ASizeT>(whole), restCount);
            mostPortalSamples = std::min(leastPortalSamples + static_cast<ASizeT>(expected > whole), restCount);
            portalSamples = number < expected - whole ? mostPortalSamples : leastPortalSamples;
            portalOffset = sequenceOffset2D(deriveSeed(incidentRay.strataSeed, PortalSeed));
        }
        enum class Part : std::uint8_t
        {
            Peaks,
            Rest,
            Portals
        };

        // The samples first to first + count - 1 of the hit's sequence (of stride points per sub-sample), among the
        // peaks, the rest or the portals' directions, 8 at a time:
        // their directions, densities, cosines, MIS weights (the strategies' counts the most samples, so that the rays
        // that find the background weigh it alike; the densities those of all directions, as theirs) and the
        // highlight's BRDF terms in SIMD lanes; the background's radiance and the shadow rays one by one. A peak's
        // sample counts by its peak's cosine, not its own, also where it lies below the horizon itself (as a sample
        // that doesn't arrive), and adds its light's luminance by that cosine per density to unshadowed: what the
        // peaks' irradiance is the sum of, so that their ratio is a share of it (by the samples' own cosines, at the
        // sun's terminator the few dim samples above the horizon stood for all of the irradiance: specks)
        const auto samplePart = [&](const Part part, const ASizeT first, const ASizeT count, const ASizeT stride,
                                    spectral::SpectralVector& diffuse, spectral::SpectralVector& highlight,
                                    Float& unshadowed)
        {
            const auto peaks = part == Part::Peaks;
            Float3x8 directions;
            Float8 NoLs;
            brdf::SpecularFresnel::AlbedoTerms diffuseTerms;
            Float8 diffuseWeights;
            Float8 irradianceWeights;
            brdf::SpecularFresnel::AngularTerms fresnelTerms;
            Float8 highlightWeights;
            // the lanes that light the surface, and those that count, as bits
            auto litLanes = Zero<Int_32>();
            auto countedLanes = Zero<Int_32>();
            for (auto sample = Zero<ASizeT>(); sample < count; ++sample)
            {
                const auto lane = sample % Float3x8::SIZE_SOA;
                if (lane == Zero<ASizeT>())
                {
                    Float8 xiX, xiY, densities;
                    auto sampledPeaks = Zero<Float8>();
                    sequencePoints2D(
                        part == Part::Portals ? portalOffset : sequenceOffset,
                        stratifiedIndex(incidentRay.stratum, stride, first + sample), xiX, xiY
                    );
                    Float8 portalDensities;
                    const auto sampled =
                        peaks ? environmentShader.samplePeakDirections(xiX, xiY, densities, sampledPeaks)
                              : part == Part::Rest ? environmentShader.sampleRestDirections(xiX, xiY, densities)
                                                   : portalView.sample(xiX, xiY, portalDensities);
                    // The densities the heuristics weigh by: those of all directions, with portals the mixture's,
                    // as the rays that find the background take them (LightShare). The rest's own are those per
                    // its share of the light, which the samples' sum is scaled by: the portals' part times that
                    // share, so that the sum is the mixture's. A portal's direction among the peaks is none of the
                    // rest's.
                    auto misDensities = densities;
                    if (!peaks && portalShare > Zero<Float>())
                    {
                        auto restDensities = densities;
                        if (part == Part::Portals)
                        {
                            densities = environmentShader.density(sampled);
                            restDensities = peaked ? environmentShader.restDensity(sampled) : densities;
                        }
                        else
                        {
                            portalDensities = portalView.density(sampled);
                        }
                        const auto others = Float8(One<Float>() - portalShare);
                        misDensities = Float8(portalShare) * portalDensities + others * densities;
                        densities = select(
                            restDensities > Zero<Float8>(),
                            Float8(portalShare * (One<Float>() - peakShare)) * portalDensities
                                + others * restDensities,
                            Zero<Float8>()
                        );
                    }
                    const auto ownNoL = dot(sampled, convert<Float3>(N));
                    const auto NoL = peaks ? gather(peakCosines.data(), convert<Int8>(sampledPeaks)) : ownNoL;
                    const auto counted = (NoL > Zero<Float8>()) & (densities > Zero<Float8>());
                    const auto above = counted & (ownNoL > Zero<Float8>())
                        & (dot(sampled, convert<Float3>(intersection.surfaceNormal)) > Zero<Float8>());
                    const auto perDensity = select(counted, One<Float8>() / densities, Zero<Float8>());
                    directions = sampled;
                    NoLs = select(above, NoL, Zero<Float8>());
                    diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                    litLanes = static_cast<Int_32>(isNegative(NoLs > Zero<Float8>()));
                    countedLanes = static_cast<Int_32>(isNegative(counted));
                    const auto diffuseMis =
                        diffuseRays > Zero<ASizeT>()
                            ? powerHeuristic(
                                  static_cast<Float>(maxSamples), misDensities, static_cast<Float>(diffuseRays),
                                  max(NoL, Zero<Float8>()) * Float8(ReciprocalPi<Float>())
                              )
                            : One<Float8>();
                    irradianceWeights = NoL * perDensity;
                    diffuseWeights = irradianceWeights * diffuseMis;
                    if (glossy)
                    {
                        const auto DG = lobe.value(sampled, Zero<Float>());
                        const auto glossyMis =
                            glossyRays > Zero<ASizeT>()
                                ? powerHeuristic(
                                      static_cast<Float>(maxSamples), misDensities, static_cast<Float>(glossyRays),
                                      glossyRayPdf(
                                          intersection, lobe, sampled, NoL,
                                          dot(sampled, convert<Float3>(intersection.surfaceNormal))
                                      )
                                  )
                                : One<Float8>();
                        fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(sampled));
                        highlightWeights = DG * NoL * perDensity * glossyMis;
                    }
                }
                if (((peaks ? countedLanes : litLanes) & (One<Int_32>() << lane)) == Zero<Int_32>())
                {
                    continue;
                }
                const auto direction = convert<Float4>(aos(directions, lane));
                shadowRay.ray.setDirection(direction);
                auto radiance = Zero<spectral::SpectralVector>();
                if (peaks)
                {
                    // a peak's sample counts by its light whether it arrives or not
                    radiance = sampleBackground(
                        direction, spectralContext, Zero<Float>(), true, intersection.vertex
                    ).data;
                    const auto luminance = spectralContext.signal.brightnessOf(spectral::Spectrum{radiance});
                    if (!(luminance > Zero<Float>()))
                    {
                        continue;
                    }
                    unshadowed += luminance * irradianceWeights[lane];
                    if ((litLanes & (One<Int_32>() << lane)) == Zero<Int_32>())
                    {
                        continue;
                    }
                }
                const auto lit = throughAir(
                    spectralContext, shadowRay,
                    computeLitAreaFraction(shadowRay, intersection, slot, spectralContext, shadowCache, statistics)
                );
                if (!(spectral::spectralMax(lit) > Zero<Float>()))
                {
                    continue;
                }
                radiance =
                    (peaks
                         ? radiance
                         : sampleBackground(direction, spectralContext, Zero<Float>(), true, intersection.vertex).data)
                    * lit;
                diffuse += radiance * spectral::SpectralVector(diffuseWeights[lane])
                    * diffuseShareOf(fresnel, diffuseTerms, lane);
                if (glossy)
                {
                    highlight += radiance * fresnel.reflectanceOf(fresnelTerms[lane]) * compensation
                        * spectral::SpectralVector(highlightWeights[lane]);
                }
            }
        };

        // The rest: each sample by its density among the rest, the density of all per the rest's share
        auto diffuse = Zero<spectral::SpectralVector>();
        auto highlight = Zero<spectral::SpectralVector>();
        auto unshadowed = Zero<Float>();
        const auto restSamples = restCount;
        samplePart(
            Part::Rest, peakSamples, restSamples - portalSamples, samples - leastPortalSamples, diffuse, highlight,
            unshadowed
        );
        if (portalSamples > Zero<ASizeT>())
        {
            samplePart(
                Part::Portals, Zero<ASizeT>(), portalSamples, mostPortalSamples, diffuse, highlight, unshadowed
            );
        }
        const auto perSample =
            spectral::SpectralVector((One<Float>() - peakShare) / static_cast<Float>(restSamples));
        lighting.diffuse += spectral::Spectrum{diffuse * perSample};
        if (glossy)
        {
            lighting.specular += spectral::Spectrum{highlight * perSample};
        }
        if (!peaked)
        {
            return;
        }
        // The peaks: their irradiance (its luminance: the sampler's cells) times the share of their samples' light
        // that arrives, each sample weighed by its unshadowed light (a ratio estimator, as the area lights'): without
        // shadows the peaks' light itself, whatever the samples, as a directional light's. The highlight alike, its
        // samples' lobe values weighed by their light.
        auto peakDiffuse = Zero<spectral::SpectralVector>();
        auto peakHighlight = Zero<spectral::SpectralVector>();
        samplePart(Part::Peaks, Zero<ASizeT>(), peakSamples, samples, peakDiffuse, peakHighlight, unshadowed);
        if (!(unshadowed > Zero<Float>()))
        {
            return;
        }
        const auto perLight = spectral::SpectralVector(peakIrradiance / unshadowed);
        lighting.diffuse += spectral::Spectrum{peakDiffuse * perLight};
        if (glossy)
        {
            lighting.specular += spectral::Spectrum{peakHighlight * perLight};
        }
    }

    SceneShader::PointLightIncidence SceneShader::pointLightIncidence(
        const LightInfo& light, const SceneIntersection& intersection, const Float4& adaptedVisibilityCutoff
    ) noexcept
    {
        auto incidence = PointLightIncidence();
        incidence.lit = false;
        // a dark light lights nothing, without shadow rays (a sky's sun below the horizon)
        if (!(light.intensity > Zero<Float>()))
        {
            return incidence;
        }
        // a spot's point emitter: its light comes from the emitter (through a lens from the lens's point it passes),
        // its shadow ray ends at the shutter, its cone takes its share
        if (light.isSpot())
        {
            const auto [direction, distance, shadowDistance, factor, goboColor] =
                light.spot->pointEmitterIncidence(intersection.vertex - light.position);
            incidence.direction = direction;
            incidence.distance = Float4(distance);
            incidence.shadowDistance = Float4(shadowDistance);
            incidence.goboColor = goboColor;
            incidence.colored = light.spot->hasColoredGobo();
            if (!(factor > Zero<Float>()) || isNegative(dotv(incidence.direction, intersection.surfaceNormal)))
            {
                return incidence;
            }
            incidence.diffuseIntensity = lambertDiffuseIntensity(incidence.direction, intersection.smoothedNormal);
            incidence.attenuatedDiffuseIntensity = incidence.diffuseIntensity * Float4(factor);
            incidence.lit = allTrue(incidence.attenuatedDiffuseIntensity >= adaptedVisibilityCutoff);
            return incidence;
        }

        // a directional light comes from the same direction everywhere, from infinitely far
        const auto directional = light.isDirectional();
        const Float4 lightDirection = light.position - intersection.vertex;
        incidence.distance = directional ? Float4(std::numeric_limits<Float>::max()) : lengthv(lightDirection);
        incidence.shadowDistance = incidence.distance;
        incidence.direction = directional ? light.direction : lightDirection / incidence.distance;

        // a sphere light lights while a part of it is above the horizon, by its exact form factor where the horizon
        // cuts it
        if (!directional && light.radius > Zero<Float>())
        {
            const auto sinSigma = min(Float4(light.radius) / incidence.distance, Float4(MaxSphereSin));
            if (anyTrue(dot3v(incidence.direction, intersection.surfaceNormal) < -sinSigma))
            {
                return incidence;
            }
            incidence.diffuseIntensity = lambertDiffuseIntensity(incidence.direction, intersection.smoothedNormal);
            const auto cosTheta = x(incidence.diffuseIntensity);
            const auto sinSigmaSqr = min(x(sqr(sinSigma)), MaxSphereSinSqr);
            // a branch, not a select: most hits see the whole sphere, and the cut sphere's irradiance takes 14 ns
            incidence.attenuatedDiffuseIntensity =
                sqr(cosTheta) > sinSigmaSqr
                    ? inverseSquareIntensity(incidence.distance, max(incidence.diffuseIntensity, Zero<Float4>()))
                    : Float4(sphereIrradiance(cosTheta, sinSigmaSqr) * sphereLightRadianceScale(light));
            incidence.lit = allTrue(incidence.attenuatedDiffuseIntensity >= adaptedVisibilityCutoff);
            return incidence;
        }

        if (isNegative(dotv(incidence.direction, intersection.surfaceNormal)))
        {
            return incidence;
        }
        incidence.diffuseIntensity = lambertDiffuseIntensity(incidence.direction, intersection.smoothedNormal);
        if (allTrue(incidence.diffuseIntensity < adaptedVisibilityCutoff))
        {
            return incidence;
        }
        // a directional light's emittance is an irradiance, a point light's an intensity (a photometric light's in its
        // brightest direction, its profile's share of it towards the intersection)
        incidence.attenuatedDiffuseIntensity =
            directional ? incidence.diffuseIntensity
                        : inverseSquareIntensity(incidence.distance, incidence.diffuseIntensity);
        if (light.shade)
        {
            incidence.attenuatedDiffuseIntensity =
                incidence.attenuatedDiffuseIntensity * Float4(light.shade->at(intersection.vertex));
        }
        if (light.isPhotometric())
        {
            incidence.attenuatedDiffuseIntensity =
                incidence.attenuatedDiffuseIntensity * Float4(light.photometric->factor(-incidence.direction));
        }
        incidence.lit = allTrue(incidence.attenuatedDiffuseIntensity >= adaptedVisibilityCutoff);
        return incidence;
    }

    ARCH_NOINLINE void SceneShader::addOpeningRest(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const ASizeT lightIndex, const LightInfo& light, const spectral::SpectralVector& compensation,
        const Float weight, RayCast& shadowRay, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        const auto toLight = zeroW(light.position - intersection.vertex);
        PointLightIncidence rest;
        rest.distance = lengthv(toLight);
        rest.direction = toLight / rest.distance;
        if (isNegative(dotv(rest.direction, intersection.surfaceNormal)))
        {
            return;
        }
        // the emittance is the peak's intensity per one side's area. The cutoff first, with the whole peak (the
        // rest's share is at most 1): most hits skip the profile's lookup
        const auto sides = light.shape->twoSided ? Two<Float>() : One<Float>();
        rest.shadowDistance = rest.distance - rest.distance * Float4(static_cast<Float>(1e-3));
        rest.diffuseIntensity = lambertDiffuseIntensity(rest.direction, intersection.smoothedNormal);
        const auto peakIntensity = inverseSquareIntensity(rest.distance, rest.diffuseIntensity)
            * Float4(light.shape->emittingArea() / sides);
        if (allTrue(peakIntensity < adaptedVisibilityCutoff))
        {
            return;
        }
        const auto share = light.photometric->restFactor(-rest.direction);
        rest.attenuatedDiffuseIntensity = peakIntensity * Float4(share);
        if (!(share > Zero<Float>()) || allTrue(rest.attenuatedDiffuseIntensity < adaptedVisibilityCutoff))
        {
            return;
        }
        addPointLight(
            incidentRay, adaptedVisibilityCutoff, roughness, fresnel, lobe, intersection, lightIndex, light, rest,
            nullptr, compensation, weight, Zero<ASizeT>(), shadowRay, shadowCache, statistics, lighting
        );
    }

    void SceneShader::addPointLight(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const ASizeT lightIndex,
        const LightInfo& light, const PointLightIncidence& incidence, const PointLightHighlight* const highlight,
        const spectral::SpectralVector& compensation, const Float weight, const ASizeT coneSamples, RayCast& shadowRay,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        const auto& spectralContext = *incidentRay.spectralContext;
        const auto directional = light.isDirectional();
#ifdef DISABLE_SHADOWING
        const auto litAreaFraction = One<spectral::SpectralVector>();
#else
        shadowRay.ray.setDirection(incidence.direction);
        // a spot's ray ends just before the shutter, where its own glowing opening lies
        const auto shadowDistance = x(incidence.shadowDistance);
        shadowRay.maxDistance =
            light.isSpot() ? shadowDistance - shadowDistance * static_cast<Float>(1e-3) : shadowDistance;
        spectral::SpectralVector litAreaFraction;
        if (directional && light.angularRadius() > Zero<Float>() && coneSamples > Zero<ASizeT>())
        {
            litAreaFraction = computeLitConeFraction(
                shadowRay, incidentRay, intersection, lightIndex, light, coneSamples, shadowCache, statistics
            );
        }
        else if (light.radius > Zero<Float>())
        {
            litAreaFraction = computeLitSphereFraction(
                shadowRay, intersection, lightIndex, light, spectralContext, shadowCache, statistics
            );
        }
        else
        {
            litAreaFraction = throughAir(
                spectralContext, shadowRay,
                computeLitAreaFraction(
                    shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics
                )
            );
        }
        if (spectral::spectralMax(litAreaFraction) < x(adaptedVisibilityCutoff))
        {
            return;
        }
#endif

        const auto intensity = litAreaFraction * Float8(incidence.attenuatedDiffuseIntensity * Float4(weight));
        const auto lightContribution = spectralContext.lightEmittance[lightIndex]
            * (intensity * goboShare(incidence.colored, incidence.goboColor, spectralContext));

        lighting.diffuse += lightContribution * diffuseShare(fresnel, roughness, x(incidence.diffuseIntensity));
        // a mirror reflects a sphere light's emissive sphere instead, and a directional light's disc where the
        // background shows it (or draws it)
        if (const auto isSphereLight = light.radius > Zero<Float>();
            fresnel.reflects()
            && (!(isSphereLight || (directional && (light.showsDisc || light.drawnByBackground)))
                || roughness > brdf::MirrorRoughness))
        {
            if (highlight)
            {
                // with the multiple scattering between the microfacets compensated
                const auto F = fresnel.reflectanceOf(highlight->fresnelTerm) * compensation;
                lighting.specular += lightContribution * (F * highlight->value);
                return;
            }
            // a sphere light widens the lobe by its size, the normalization keeps the energy (Karis 2013); a
            // directional light by its angular radius, without the normalization: the lobe convolved with its cone
            // (a mirror shows its disk this way, unless the background shows it)
            const auto spread = isSphereLight ? light.radius / x(incidence.distance)
                                : directional ? light.angularRadiusSine()
                                              : Zero<Float>();
            const auto normalization = isSphereLight ? lobe.spreadNormalization(spread) : One<Float>();
            const auto from = highlightFrom(lobe, incidence.direction, spread);
            // with the multiple scattering between the microfacets compensated
            const auto F = fresnel.reflectance(Float4(from.fresnelCosine)) * compensation;
            lighting.specular += lightContribution * (F * (from.value * normalization));
        }
    }

    void SceneShader::sampleBoxLight(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const spectral::SpectralVector& compensation, const ASizeT lightIndex,
        const LightInfo& light, const ASizeT maxSamples, const ASizeT firstSamples, const ASizeT glossyRays,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        constexpr UInt_32 SeedOffset = 0x1000u;

        const auto& spectralContext = *incidentRay.spectralContext;
        const auto N = intersection.smoothedNormal;
        const BoxLightFaces faces(light, intersection.vertex, N);
        const auto& radiance = spectralContext.lightEmittance[lightIndex];
        // an image on its faces: the samples carry its factor at their points, as a spot's carry its gobo's
        const auto* const lightSurface = light.surface.get();
        const auto coloredSurface = lightSurface && lightSurface->isColored();
        const auto fromCenter = zeroW(intersection.vertex - light.position);
        // the diffuse reflection without shadows (Lambert: the irradiance / pi) bounds what the light adds, with an
        // image by the most its factor gets
        const auto plainRadianceMax = spectral::spectralMax(radiance.data);
        const auto radianceMax = lightSurface ? plainRadianceMax * lightSurface->radianceBound() : plainRadianceMax;
        if (faces.faceCount == Zero<ASizeT>()
            || faces.projectedSolidAngle * ReciprocalPi<Float>() * radianceMax < x(adaptedVisibilityCutoff))
        {
            return;
        }

        // the highlight of light from the direction L of a source of the spread: the lobe's value with its Fresnel and
        // the compensation of the multiple scattering between the microfacets; a mirror reflects the light's emissive
        // box instead
        const auto glossy = fresnel.reflects() && roughness > brdf::MirrorRoughness;
        const auto brdfFrom = [&](const Float4& L, const Float spread)
        {
            const auto from = highlightFrom(lobe, L, spread);
            return fresnel.reflectance(Float4(from.fresnelCosine)) * compensation
                * spectral::SpectralVector(from.value);
        };

#ifndef DISABLE_SHADOWING
        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            Zero<Float>()
        );
#endif
        // ending just before the face, the ray can't hit the light's own emissive box
        const auto traceTo = [&](const Float4& direction, const Float distance)
        {
#ifdef DISABLE_SHADOWING
            return One<spectral::SpectralVector>();
#else
            shadowRay.ray.setDirection(direction);
            shadowRay.maxDistance = distance - distance * static_cast<Float>(1e-3);
            return computeLitAreaFraction(
                shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics
            );
#endif
        };

        if (maxSamples == Zero<ASizeT>())
        {
            ASizeT nearestFace;
            const auto toNearest = faces.nearestPoint(nearestFace);
            const auto nearestDistance = length3(toNearest);
            const auto toNearestDirection = toNearest / nearestDistance;
            const auto arrived = throughAir(
                spectralContext, intersection.vertex, toNearestDirection, nearestDistance,
                traceTo(toNearestDirection, nearestDistance)
            );
            // an image's factor at that point for the whole light
            const auto litFraction = lightSurface
                ? arrived * surfaceShare(light, fromCenter + toNearest, -toNearestDirection, spectralContext)
                : arrived;
            const auto share = diffuseShare(fresnel, roughness, dot3(N, toNearest) / nearestDistance);
            lighting.diffuse +=
                radiance * (litFraction * share * spectral::SpectralVector(faces.projectedSolidAngle));
            if (!glossy)
            {
                return;
            }

            // without samples, each face's highlight from its representative point, with the face as a sphere of the
            // same solid angle (seen from its polygon's mean corner) widening the lobe as a sphere light does and the
            // normalization keeping the energy (Karis 2013)
            for (auto face = Zero<ASizeT>(); face < faces.faceCount; ++face)
            {
                const auto& f = faces.faces[face];
                const auto L = normalize3(faces.representativePoint(face, intersection.reflectedDirection));
                auto toCenter = Zero<Float4>();
                for (auto i = Zero<ASizeT>(); i < f.vertexCount; ++i)
                {
                    toCenter += f.vertices[i];
                }
                toCenter = toCenter / static_cast<Float>(f.vertexCount);
                const auto centerDistanceSquared = dot3(toCenter, toCenter);
                const auto solidAngle = f.area * vectorization::abs(dot3(f.normal, toCenter))
                    / (centerDistanceSquared * vectorization::sqrt(centerDistanceSquared));
                const auto spread = spreadOf(solidAngle);
                const auto normalization =
                    spectral::SpectralVector(lobe.spreadNormalization(spread) * f.projectedSolidAngle);
                lighting.specular += radiance * (litFraction * normalization * brdfFrom(L, spread));
            }
            return;
        }

        const auto samples = areaLightSamples(maxSamples, incidentRay.visibilityIndex);
        const auto seed = deriveSeed(incidentRay.strataSeed, SeedOffset + static_cast<UInt_32>(lightIndex));
        const auto sequenceOffset = sequenceOffset2D(seed);

        // the rays weighed by the irradiance from their points: the lit share of the irradiance. The highlight is
        // their mean BRDF times that irradiance (light sampling, unbiased, exact shadows), each weighed against the
        // glossy rays by the density of its direction: the distance squared per cosine at the face and visible area.
        auto lit = Zero<spectral::SpectralVector>();
        auto coupledLit = Zero<spectral::SpectralVector>();
        auto weights = Zero<Float>();
        auto highlight = Zero<spectral::SpectralVector>();
        // the samples 8 at a time: the faces' points, their directions, cosines and weights and the highlight's BRDF
        // terms in SIMD lanes; the shadow rays one by one
        Float3x8 directions;
        Float8 distances;
        Float8 NoLs;
        brdf::SpecularFresnel::AlbedoTerms diffuseTerms;
        Float8 irradianceWeights;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 highlightWeights;
        // the lanes whose points light the surface, as bits
        auto weighted = Zero<Int_32>();
        Float8 surfacePeaks;
        Float3x8 surfaceColors;
        // an image's light may lie in a small part of it: half of the points by the images' brightness then (the
        // surface's table), half by the area, each weighed by the density of the two together (per solid angle)
        const auto byImages = lightSurface && lightSurface->spreadsByImages();
        const auto bothSides = byImages && lightSurface->glowsFromBothSides();
        // the rays taken: all, or the first ones where they agree (firstSamples) and give no highlight, whose BRDF
        // varies over the light's points, nor an image, whose factor does (a falloff's too, but a hidden light is
        // hidden)
        const auto fallsOff = lightSurface && lightSurface->onlyFallsOff();
        auto agreement = ShadowAgreement();
        auto taken = samples;
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            if (sample == firstSamples && sample > Zero<ASizeT>() && !glossy && agreement.unanimous()
                && (!lightSurface || (fallsOff && !agreement.lit)))
            {
                taken = sample;
                break;
            }
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                Float8 xiX, xiY;
                sequencePoints2D(sequenceOffset, stratifiedIndex(incidentRay.stratum, samples, sample), xiX, xiY);
                Float3x8 faceNormals;
                Float3x8 toPoints;
                // the lanes whose points are the light's: all but the table's beyond a part's outline
                auto onLight = Zero<Float8>() == Zero<Float8>();
                if (byImages)
                {
                    const auto fromTable = xiX >= Half<Float8>();
                    const auto xi = min(select(fromTable, xiX + xiX - One<Float8>(), xiX + xiX), Float8(BelowOne));
                    const auto byArea = faces.samplePoints(xi, xiY, faceNormals);
                    const auto byTable = lightSurface->samplePoints(light, xi, xiY);
                    toPoints = select(fromTable, byTable.fromCenter - Float3x8(convert<Float3>(fromCenter)), byArea);
                    onLight = !fromTable | (byTable.densities > Zero<Float8>());
                }
                else
                {
                    toPoints = faces.samplePoints(xiX, xiY, faceNormals);
                }
                const auto distancesSquared = dot(toPoints, toPoints);
                const auto pointDistances = vectorization::sqrt(distancesSquared);
                const auto pointDirections = toPoints / pointDistances;
                const auto pointNoL = dot(pointDirections, convert<Float3>(N));
                Float8 faceCosines;
                // the density of the points' directions for the weights against the glossy rays
                Float8 pointDensities;
                if (byImages)
                {
                    const auto tableDensities = lightSurface->densitiesAt(
                        light, toPoints + Float3x8(convert<Float3>(fromCenter)), faceNormals
                    );
                    const auto cosines = -dot(faceNormals, pointDirections);
                    faceCosines = bothSides ? abs(cosines) : cosines;
                    const auto lightsHit = onLight & (pointNoL > Zero<Float8>()) & (faceCosines > Zero<Float8>());
                    pointDensities = (Float8(One<Float>() / faces.area) + tableDensities) * Half<Float8>()
                        * distancesSquared / faceCosines;
                    irradianceWeights = select(lightsHit, pointNoL / pointDensities, Zero<Float8>());
                }
                else
                {
                    faceCosines = -dot(faceNormals, pointDirections);
                    pointDensities = distancesSquared / (faceCosines * Float8(faces.area));
                    irradianceWeights = pointNoL * faceCosines / distancesSquared;
                }
                directions = pointDirections;
                distances = pointDistances;
                NoLs = pointNoL;
                diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                weighted = static_cast<Int_32>(isNegative(irradianceWeights > Zero<Float8>()));
                if (lightSurface)
                {
                    const auto factors =
                        lightSurface->factorsAt(light, toPoints + Float3x8(convert<Float3>(fromCenter)), -directions);
                    surfacePeaks = factors.peaks;
                    surfaceColors = factors.colors;
                }
                if (glossy)
                {
                    // the BRDF from the points' directions (without its Fresnel term and the compensation), weighed
                    // against the glossy rays by the density of the directions: the distance squared per cosine at
                    // the face and visible area
                    const auto DG = lobe.value(pointDirections, Zero<Float>());
                    const auto misWeights =
                        glossyRays > Zero<ASizeT>()
                            ? powerHeuristic(
                                static_cast<Float>(samples), pointDensities,
                                static_cast<Float>(glossyRays),
                                glossyRayPdf(
                                    intersection, lobe, pointDirections, pointNoL,
                                    dot(pointDirections, convert<Float3>(intersection.surfaceNormal))
                                )
                            )
                            : One<Float8>();
                    fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(pointDirections));
                    highlightWeights = DG * misWeights;
                }
            }
            const auto weight = irradianceWeights[lane];
            if ((weighted & (One<Int_32>() << lane)) == Zero<Int_32>())
            {
                continue;
            }
            // a point where the image is black sends nothing: no ray
            if (lightSurface && !(surfacePeaks[lane] > Zero<Float>()))
            {
                weights += weight;
                continue;
            }
            auto rayFraction = traceTo(convert<Float4>(aos(directions, lane)), distances[lane]);
            agreement.add(rayFraction);
            ARCH_INLINE_CALLS rayFraction = throughAir(
                spectralContext, intersection.vertex, convert<Float4>(aos(directions, lane)), distances[lane],
                rayFraction
            );
            const auto litWeight = lightSurface
                ? rayFraction * goboShare(coloredSurface, convert<Float4>(aos(surfaceColors, lane)), spectralContext)
                    * spectral::SpectralVector(weight * surfacePeaks[lane])
                : rayFraction * spectral::SpectralVector(weight);
            lit += litWeight;
            coupledLit += litWeight * diffuseShareOf(fresnel, diffuseTerms, lane);
            weights += weight;
            if (glossy)
            {
                highlight += litWeight * fresnel.reflectanceOf(fresnelTerms[lane]) * compensation
                    * spectral::SpectralVector(highlightWeights[lane]);
            }
        }
        if (!(weights > Zero<Float>()))
        {
            return;
        }

        // the highlight stays even where the cutoff drops the diffuse light: the glossy rays left this light's share
        // to it (lightPointDensity)
        if (glossy)
        {
            // the weights are per the points' density: per area the faces' area, per solid angle with a table
            const auto perSample =
                spectral::SpectralVector((byImages ? One<Float>() : faces.area) / static_cast<Float>(taken));
            lighting.specular += radiance * (highlight * perSample);
        }
        if (const auto litFraction = lit * spectral::SpectralVector(One<Float>() / weights);
            spectral::spectralMax(litFraction) * faces.projectedSolidAngle * ReciprocalPi<Float>() * plainRadianceMax
            < x(adaptedVisibilityCutoff))
        {
            return;
        }
        const auto coupledLitFraction = coupledLit * spectral::SpectralVector(One<Float>() / weights);
        lighting.diffuse += radiance * (coupledLitFraction * spectral::SpectralVector(faces.projectedSolidAngle));
    }

    Float SceneShader::shapeLightWeight(
        const Raytrace& incidentRay, const SceneIntersection& intersection, const ASizeT lightIndex,
        const LightInfo& light, RayCast& shadowRay, PerLightShadowCache::ShadowCacheType& shadowCache,
        StatisticsCookie& statistics
    ) const noexcept
    {
        const auto toLight = zeroW(light.position - intersection.vertex);
        const auto boundingRadius = light.isForm() ? light.form->boundingRadius : light.shape->boundingRadius();
        if (dot3(intersection.smoothedNormal, toLight) <= -boundingRadius)
        {
            return Zero<Float>();
        }
#ifndef DISABLE_SHADOWING
        if (incidentRay.diffuseBounce && lights.size() > AlwaysSampledLights)
        {
            // the seeds of the rays into the lights' middles, beyond those of the rays and of the point lights' picks
            constexpr UInt_32 HiddenLightSeed = 0xd000u;

            const auto xi = sequencePoint2D(
                deriveSeed(incidentRay.seed, HiddenLightSeed + static_cast<UInt_32>(lightIndex)), Zero<ASizeT>()
            );
            // to a point of the middle half of its longest extent, up to the sphere that holds it
            const auto longestHalfExtent = light.isForm() ? light.form->longestHalfExtent
                                                          : light.shape->longestHalfExtent();
            const auto toMiddle = multiplyAdd(longestHalfExtent, Float4(x(xi) - Half<Float>()), toLight);
            const auto distance = length3(toMiddle);
            shadowRay.maxDistance = distance - boundingRadius;
            if (shadowRay.maxDistance > Zero<Float>())
            {
                shadowRay.ray.setDirection(toMiddle / distance);
                const auto lit = computeLitAreaFraction(
                    shadowRay, intersection, lightIndex, *incidentRay.spectralContext, shadowCache, statistics
                );
                if (!(spectral::spectralMax(lit) > Zero<Float>()))
                {
                    return y(xi) < HiddenLightShare ? One<Float>() / HiddenLightShare : Zero<Float>();
                }
            }
        }
#endif
        return One<Float>();
    }

    void SceneShader::samplePatchLight(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const spectral::SpectralVector& compensation, const ASizeT lightIndex,
        const LightInfo& light, const ASizeT maxSamples, const ASizeT firstSamples, const ASizeT glossyRays,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        constexpr UInt_32 SeedOffset = 0x1000u;
        constexpr UInt_32 ReflectedSeedOffset = 0x6000u;

        const auto& spectralContext = *incidentRay.spectralContext;
        // a spot's luminaire (its filters, its hull), none for a disc, tube or form light
        const auto* const spot = light.isSpot() ? &*light.spot : nullptr;
        // a photometric light's profile, by which its opening's radiance follows the direction; none for the others
        const auto* const photometric = light.isPhotometric() ? &*light.photometric : nullptr;
        // a disc or tube light's image, whose factor its samples carry at the points where their rays meet it
        const auto* const lightSurface = light.surface.get();
        const auto N = intersection.smoothedNormal;
        const SpotLightPatch patch(light, intersection.vertex, N);
        const auto fromShutter = zeroW(intersection.vertex - light.position);
        const auto& radiance = spectralContext.lightEmittance[lightIndex];
        const auto radianceMax = spectral::spectralMax(radiance.data);
        // the most the light's radiance gets: its emittance, a photometric opening's by its brightest direction
        const auto radianceBound = radianceMax * radianceBoundOf(light);
        if (!(patch.height > Zero<Float>()))
        {
            return;
        }

        // A mirrored hull: its reflectance per bounce and its powers. The exact irradiance per radiance without shadows
        // is the direct part's and its images' (each times the reflectance to its bounces); the other bounces (a curved
        // hull's, those beyond the images') bring light that traced ways gather.
        const auto mirrored = spot && spot->hasReflector();
        const auto reflectance = mirrored ? spectralContext.hullReflectanceOf(*spot).data
                                          : Zero<spectral::SpectralVector>();
        spectral::SpectralVector reflectancePowers[SpotLightGeometry::MaxTracedBounces + 1];
        reflectancePowers[0] = One<spectral::SpectralVector>();
        const auto mostBounces = mirrored ? SpotLightGeometry::MaxTracedBounces : Zero<ASizeT>();
        for (auto power = One<ASizeT>(); power <= mostBounces; ++power)
        {
            reflectancePowers[power] = reflectancePowers[power - 1] * reflectance;
        }
        const auto reflectanceMax = spectral::spectralMax(reflectance);
        auto exact = spectral::SpectralVector(patch.projectedSolidAngle);
        for (const auto& image : patch.images)
        {
            exact += reflectancePowers[image.bounces] * spectral::SpectralVector(image.projectedSolidAngle);
        }
        // the diffuse reflection without shadows and honeycomb (Lambert: the irradiance / pi) bounds what the light adds
        const auto exactBound = patchIrradianceBound(patch, reflectanceMax);
        const auto tracedBound =
            mirrored ? tracedIrradianceBound(*spot, fromShutter, patch.height, N, reflectanceMax) : Zero<Float>();
        const auto visible = [&](const Float bound)
        {
            return !(bound * ReciprocalPi<Float>() * radianceBound < x(adaptedVisibilityCutoff));
        };
        const auto tracedBounces = mirrored ? spot->untracedBounces() + One<ASizeT>() : Zero<ASizeT>();
        const auto traced = tracedBound > Zero<Float>() && visible(tracedBound);
        if ((!(patch.totalArea > Zero<Float>()) && !traced) || !visible(exactBound + tracedBound))
        {
            return;
        }
        const auto coloredGobo = (spot && spot->hasColoredGobo()) || (lightSurface && lightSurface->isColored());

        // the highlight of light from the direction L of a source of the spread: the lobe's value with its Fresnel and
        // the compensation of the multiple scattering between the microfacets
        const auto glossy = fresnel.reflects() && roughness > brdf::MirrorRoughness;
        const auto brdfFrom = [&](const Float4& L, const Float spread)
        {
            const auto from = highlightFrom(lobe, L, spread);
            return fresnel.reflectance(Float4(from.fresnelCosine)) * compensation
                * spectral::SpectralVector(from.value);
        };

#ifndef DISABLE_SHADOWING
        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            Zero<Float>()
        );
#endif
        // ending just before the shutter: inside the hull the light's way is known
        const auto traceTo = [&](const Float4& direction, const Float shutterDistance)
        {
#ifdef DISABLE_SHADOWING
            return One<spectral::SpectralVector>();
#else
            shadowRay.ray.setDirection(direction);
            shadowRay.maxDistance = shutterDistance - shutterDistance * static_cast<Float>(1e-3);
            return computeLitAreaFraction(
                shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics
            );
#endif
        };

        if (maxSamples == Zero<ASizeT>())
        {
            if (traced)
            {
                // A mirrored hull's traced bounces from the same points of the opening everywhere: their irradiance per
                // radiance times the reflectance to their bounces, the highlight from each (the lobe widened by the
                // point's share of the opening, as the part's below), shadowed along one ray to their center
                auto reflected = Zero<spectral::SpectralVector>();
                auto reflectedHighlight = Zero<spectral::SpectralVector>();
                auto weighedPoints = Zero<Float4>();
                auto weightSum = Zero<Float>();
                const auto perPoint = spot->shutterArea() / static_cast<Float>(HullQuadraturePoints);
                const auto openingDistance = length3(fromShutter);
                const auto solidAngle = perPoint * patch.height / (sqr(openingDistance) * openingDistance);
                const auto spread = spreadOf(solidAngle);
                const auto offset = sequenceOffset2D(Zero<UInt_32>());
                Float3x8 points;
                Float3x8 goboColors;
                Float8 DGs;
                brdf::SpecularFresnel::AngularTerms fresnelTerms;
                for (auto first = Zero<ASizeT>(); first < HullQuadraturePoints; first += Float3x8::SIZE_SOA)
                {
                    Float8 xiX, xiY;
                    sequencePoints2D(offset, first, xiX, xiY);
                    const auto ways = SpotHullWays::trace(*spot, fromShutter, N, xiX, xiY, tracedBounces);
                    if (ways.hits == Zero<UInt_32>())
                    {
                        continue;
                    }
                    points = ways.toPoints;
                    goboColors = ways.goboColors;
                    const auto weights =
                        ways.NoLs * ways.openingCosines / ways.distancesSquared * ways.transmissions * Float8(perPoint);
                    if (glossy)
                    {
                        DGs = lobe.value(ways.directions, spread);
                        fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(ways.directions));
                    }
                    for (auto hits = ways.hits; hits != Zero<UInt_32>(); hits &= hits - One<UInt_32>())
                    {
                        const auto lane = static_cast<ASizeT>(std::countr_zero(hits));
                        const auto brought = reflectancePowers[static_cast<ASizeT>(ways.bounces[lane])]
                            * goboShare(coloredGobo, convert<Float4>(aos(goboColors, lane)), spectralContext)
                            * spectral::SpectralVector(weights[lane]);
                        reflected += brought;
                        weighedPoints =
                            multiplyAdd(convert<Float4>(aos(points, lane)), Float4(weights[lane]), weighedPoints);
                        weightSum += weights[lane];
                        if (glossy)
                        {
                            reflectedHighlight += brought * fresnel.reflectanceOf(fresnelTerms[lane])
                                * spectral::SpectralVector(DGs[lane]);
                        }
                    }
                }
                if (weightSum > Zero<Float>())
                {
                    const auto toCenter = normalize3(weighedPoints);
                    const auto openingDistanceAlong = patch.shutterDistance(toCenter);
                    const auto litFraction = throughAir(
                        spectralContext, intersection.vertex, toCenter, openingDistanceAlong,
                        traceTo(toCenter, openingDistanceAlong)
                    );
                    lighting.diffuse +=
                        radiance * (reflected * litFraction * diffuseShare(fresnel, roughness, dot3(N, toCenter)));
                    if (glossy)
                    {
                        lighting.specular += radiance
                            * (reflectedHighlight * litFraction * compensation
                               * spectral::SpectralVector(lobe.spreadNormalization(spread)));
                    }
                }
            }

            // one ray to the centroid of the direct part (or of the first image), the honeycomb's and the gobo's
            // transmission along it, a photometric opening's radiance towards the hit from there
            if (!(patch.totalArea > Zero<Float>()))
            {
                return;
            }
            const auto& part = patch.area > Zero<Float>() ? patch : patch.images.front();
            const auto centroidDistance = length3(part.centroid);
            const auto toCentroid = part.centroid / centroidDistance;
            const auto shadow = patch.shutterDistance(toCentroid);
            auto transmission = One<spectral::SpectralVector>();
            if (spot)
            {
                const auto [peak, color] = spot->goboAlong(part.centroid + fromShutter, toCentroid);
                transmission = goboShare(coloredGobo, color, spectralContext)
                    * spectral::SpectralVector(spot->transmission(-toCentroid) * peak);
            }
            else if (photometric)
            {
                transmission = spectral::SpectralVector(photometric->radianceFactor(-toCentroid));
            }
            else if (lightSurface && shadow < Infinity<Float>())
            {
                transmission = surfaceShare(light, fromShutter + toCentroid * shadow, -toCentroid, spectralContext);
            }
            const auto litFraction = throughAir(
                    spectralContext, intersection.vertex, toCentroid, shadow, traceTo(toCentroid, shadow)
                )
                * transmission;
            const auto share = diffuseShare(fresnel, roughness, dot3(N, toCentroid));
            lighting.diffuse += radiance * (litFraction * share * exact);
            if (!glossy)
            {
                return;
            }

            // the highlight from the representative point, with the part as a sphere of the same solid angle (seen from
            // its centroid) widening the lobe as a sphere light does and the normalization keeping the energy
            const auto L = normalize3(part.representativePoint(intersection.reflectedDirection));
            const auto solidAngle = part.area * vectorization::abs(dot3(part.normal, part.centroid))
                / (sqr(centroidDistance) * centroidDistance);
            const auto spread = spreadOf(solidAngle);
            const auto normalization = spectral::SpectralVector(lobe.spreadNormalization(spread)) * exact;
            lighting.specular += radiance * (litFraction * normalization * brdfFrom(L, spread));
            return;
        }

        const auto samples = areaLightSamples(maxSamples, incidentRay.visibilityIndex);
        // the samples 8 at a time: their points, directions, cosines, weights and transmissions, and the highlight's BRDF
        // terms in SIMD lanes; the shadow rays one by one
        Float3x8 directions;
        Float8 shutterDistances;
        Float8 NoLs;
        brdf::SpecularFresnel::AlbedoTerms diffuseTerms;
        Float8 irradianceWeights;
        Float8 transmissions;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 highlightWeights;
        Float8 sampleBounces;
        // the lanes whose points light the surface, as bits
        auto weighted = Zero<Int_32>();
        Float3x8 goboColors;
        // the highlight's BRDF towards the points (without its Fresnel term and the compensation), weighed against the
        // glossy rays: their density per solid angle for the strategy that drew them
        const auto highlightTerms = [&](const Float3x8& pointDirections, const Float8& pointNoL, const Float8& pdfs)
        {
            const auto DG = lobe.value(pointDirections, Zero<Float>());
            const auto misWeights =
                glossyRays > Zero<ASizeT>()
                    ? powerHeuristic(
                        static_cast<Float>(samples), pdfs, static_cast<Float>(glossyRays),
                        glossyRayPdf(
                            intersection, lobe, pointDirections, pointNoL,
                            dot(pointDirections, convert<Float3>(intersection.surfaceNormal))
                        )
                    )
                    : One<Float8>();
            fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(pointDirections));
            highlightWeights = DG * misWeights;
        };

        // The direct part and the images: the rays weighed by the irradiance from their points, the honeycomb's and the
        // gobo's transmission along them and the reflectance to their bounces: the lit share of the exact irradiance.
        // The highlight is their mean BRDF times that irradiance (light sampling, unbiased, exact shadows), each weighed
        // against the glossy rays, which see the emitter through the opening, by the density of its direction: the
        // distance squared per cosine at the opening and the parts' area.
        if (patch.totalArea > Zero<Float>())
        {
            const auto seed = deriveSeed(incidentRay.strataSeed, SeedOffset + static_cast<UInt_32>(lightIndex));
            const auto sequenceOffset = sequenceOffset2D(seed);
            auto lit = Zero<spectral::SpectralVector>();
            auto coupledLit = Zero<spectral::SpectralVector>();
            auto weights = Zero<spectral::SpectralVector>();
            auto highlight = Zero<spectral::SpectralVector>();
            // the rays taken: all, or the first ones where they agree (firstSamples), where every point lights by its
            // irradiance alone: no highlight (its BRDF), gobo, honeycomb or mirror images (their transmissions and
            // bounces), which differ by the point. A photometric opening's radiance does too: its first rays decide
            // where the first block's points send about the same towards the hit (EvenRadianceSpread). A surface that
            // only falls off towards its edge does so smoothly: the first block's points tell its mean
            const auto fallsOff = lightSurface && lightSurface->onlyFallsOff();
            const auto uniform = !photometric && !lightSurface
                && (!spot || (!spot->hasGobo() && !(spot->honeycombSlope > Zero<Float>()) && !mirrored));
            // an image's light may lie in a small part of it: half of the points by the images' brightness then (the
            // surface's table), half by the outline's area, each weighed by the density of the two together
            const auto byImages = lightSurface && lightSurface->spreadsByImages();
            const auto bothSides = byImages && lightSurface->glowsFromBothSides();
            auto firstTaken = uniform || fallsOff ? firstSamples : Zero<ASizeT>();
            auto agreement = ShadowAgreement();
            auto taken = samples;
            for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
            {
                if (sample == firstTaken && sample > Zero<ASizeT>() && !glossy && agreement.unanimous())
                {
                    taken = sample;
                    // a photometric opening or a falling off surface seen whole: the block's other points bring their
                    // radiance towards the hit as if their rays had reached it too, so the mean is that of the
                    // block's points
                    if ((photometric || fallsOff) && agreement.lit)
                    {
                        for (auto rest = sample; rest < min(samples, Float3x8::SIZE_SOA); ++rest)
                        {
                            if ((weighted & (One<Int_32>() << rest)) == Zero<Int_32>())
                            {
                                continue;
                            }
                            const auto restWeight = spectral::SpectralVector(irradianceWeights[rest]);
                            weights += restWeight;
                            const auto litWeight = throughAir(
                                spectralContext, intersection.vertex, convert<Float4>(aos(directions, rest)),
                                shutterDistances[rest],
                                restWeight * spectral::SpectralVector(transmissions[rest])
                            );
                            lit += litWeight;
                            coupledLit += litWeight * diffuseShareOf(fresnel, diffuseTerms, rest);
                        }
                    }
                    break;
                }
                const auto lane = sample % Float3x8::SIZE_SOA;
                if (lane == Zero<ASizeT>())
                {
                    Float8 xiX, xiY, pointBounces;
                    sequencePoints2D(sequenceOffset, stratifiedIndex(incidentRay.stratum, samples, sample), xiX, xiY);
                    Float3x8 toPoints;
                    Float3x8 pointDirections;
                    Float8 pointNoL;
                    // the density of the points' directions for the weights against the glossy rays
                    Float8 pointDensities;
                    if (byImages)
                    {
                        TablePatchPoints points;
                        tablePatchPoints(light, patch, fromShutter, N, bothSides, xiX, xiY, pointBounces, points);
                        toPoints = points.toPoints;
                        pointDirections = points.directions;
                        pointNoL = points.NoLs;
                        pointDensities = points.densities;
                        irradianceWeights = points.weights;
                        shutterDistances = points.distances;
                    }
                    else
                    {
                        toPoints = patch.samplePoints(xiX, xiY, pointBounces);
                        const auto distancesSquared = dot(toPoints, toPoints);
                        const auto pointDistances = vectorization::sqrt(distancesSquared);
                        pointDirections = toPoints / pointDistances;
                        const auto openingCosines = -dot(pointDirections, convert<Float3>(patch.normal));
                        pointNoL = dot(pointDirections, convert<Float3>(N));
                        shutterDistances = patch.shutterDistances(pointDirections);
                        irradianceWeights = pointNoL * openingCosines / distancesSquared;
                        // (only the highlight's weights take it)
                        if (glossy)
                        {
                            pointDensities = distancesSquared / (openingCosines * Float8(patch.totalArea));
                        }
                    }
                    directions = pointDirections;
                    NoLs = pointNoL;
                    diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                    weighted = static_cast<Int_32>(isNegative(irradianceWeights > Zero<Float8>()));
                    auto passed = One<Float8>();
                    if (spot)
                    {
                        const auto [peaks, colors] =
                            spot->goboAlong(toPoints + Float3x8(convert<Float3>(fromShutter)), pointDirections);
                        passed = spot->transmission(-pointDirections) * peaks;
                        goboColors = colors;
                    }
                    else if (photometric)
                    {
                        // each point sends the profile's distribution: the radiance towards the hit per the emittance
                        passed = photometric->radianceFactors(-pointDirections);
                        if (sample == Zero<ASizeT>() && firstSamples > Zero<ASizeT>())
                        {
                            // the least and the most among the points that light the hit
                            const auto lighting8 = irradianceWeights > Zero<Float8>();
                            const auto least8 = select(lighting8, passed, Float8(Infinity<Float>()));
                            const auto most8 = select(lighting8, passed, Zero<Float8>());
                            const auto least4 = min(lowerHalf(least8), upperHalf(least8));
                            const auto most4 = max(lowerHalf(most8), upperHalf(most8));
                            const auto least2 = min(least4, zwxy(least4));
                            const auto most2 = max(most4, zwxy(most4));
                            const auto least = x(min(least2, yxwz(least2)));
                            const auto most = x(max(most2, yxwz(most2)));
                            if (most - least <= EvenRadianceSpread * most)
                            {
                                firstTaken = firstSamples;
                            }
                        }
                    }
                    else if (lightSurface)
                    {
                        const auto factors = lightSurface->factorsAt(
                            light, pointDirections * shutterDistances + Float3x8(convert<Float3>(fromShutter)),
                            -pointDirections, takenLanes(weighted, samples - sample)
                        );
                        passed = factors.peaks;
                        goboColors = factors.colors;
                    }
                    transmissions = passed;
                    sampleBounces = pointBounces;
                    if (glossy)
                    {
                        highlightTerms(pointDirections, pointNoL, pointDensities);
                    }
                }
                const auto weight = irradianceWeights[lane];
                if ((weighted & (One<Int_32>() << lane)) == Zero<Int_32>())
                {
                    continue;
                }
                const auto& power = reflectancePowers[static_cast<ASizeT>(sampleBounces[lane])];
                weights += power * spectral::SpectralVector(weight);
                if (!(transmissions[lane] > Zero<Float>()))
                {
                    continue;
                }
                auto rayFraction = traceTo(convert<Float4>(aos(directions, lane)), shutterDistances[lane]);
                agreement.add(rayFraction);
                ARCH_INLINE_CALLS rayFraction = throughAir(
                    spectralContext, intersection.vertex, convert<Float4>(aos(directions, lane)),
                    shutterDistances[lane], rayFraction
                );
                const auto litWeight = rayFraction * power
                    * goboShare(coloredGobo, convert<Float4>(aos(goboColors, lane)), spectralContext)
                    * spectral::SpectralVector(weight * transmissions[lane]);
                lit += litWeight;
                coupledLit += litWeight * diffuseShareOf(fresnel, diffuseTerms, lane);
                if (glossy)
                {
                    highlight += litWeight * fresnel.reflectanceOf(fresnelTerms[lane]) * compensation
                        * spectral::SpectralVector(highlightWeights[lane]);
                }
            }
            if (spectral::spectralMax(weights) > Zero<Float>())
            {
                // the highlight stays even where the cutoff drops the diffuse light: the glossy rays left this light's
                // share to it (lightPointDensity)
                if (glossy)
                {
                    // the weights are per the points' density: per area the parts' area, per solid angle with a table
                    const auto perSample = spectral::SpectralVector(
                        (byImages ? One<Float>() : patch.totalArea) / static_cast<Float>(taken)
                    );
                    lighting.specular += radiance * (highlight * perSample);
                }
                const auto safeWeights = max(weights, Epsilon<spectral::SpectralVector>());
                if (const auto litFraction = lit / safeWeights;
                    !(spectral::spectralMax(litFraction * exact) * ReciprocalPi<Float>() * radianceMax
                      < x(adaptedVisibilityCutoff)))
                {
                    lighting.diffuse += radiance * (coupledLit / safeWeights * exact);
                }
            }
        }

        if (!traced)
        {
            return;
        }

        // A mirrored hull's traced bounces (a curved hull's, those beyond the mirror images'): as many rays again,
        // uniform over the opening, traced back through the hull; those that meet the emitter bring its radiance times
        // the reflectance to their bounces (and the transmissions), weighed by the irradiance per density (the
        // opening's area per sample count): a plain Monte Carlo estimate, the shadow ray only where they meet it. The
        // highlight's directions are weighed against the glossy rays by their density, the distance squared per cosine
        // at the opening and its area.
        const auto shutterArea = spot->shutterArea();
        const auto reflectedSeed =
            deriveSeed(incidentRay.strataSeed, ReflectedSeedOffset + static_cast<UInt_32>(lightIndex));
        const auto reflectedOffset = sequenceOffset2D(reflectedSeed);
        const auto perSample = shutterArea / static_cast<Float>(samples);
        auto reflected = Zero<spectral::SpectralVector>();
        auto reflectedHighlight = Zero<spectral::SpectralVector>();
        Float8 wayWeights;
        auto hits = Zero<UInt_32>();
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                Float8 xiX, xiY;
                sequencePoints2D(reflectedOffset, stratifiedIndex(incidentRay.stratum, samples, sample), xiX, xiY);
                const auto ways = SpotHullWays::trace(*spot, fromShutter, N, xiX, xiY, tracedBounces);
                hits = ways.hits;
                if (hits != Zero<UInt_32>())
                {
                    directions = ways.directions;
                    shutterDistances = patch.shutterDistances(ways.directions);
                    NoLs = ways.NoLs;
                    diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                    wayWeights = ways.NoLs * ways.openingCosines / ways.distancesSquared * ways.transmissions
                        * Float8(perSample);
                    goboColors = ways.goboColors;
                    sampleBounces = ways.bounces;
                    if (glossy)
                    {
                        highlightTerms(
                            ways.directions, ways.NoLs,
                            ways.distancesSquared / (ways.openingCosines * Float8(shutterArea))
                        );
                    }
                }
            }
            if (((hits >> lane) & One<UInt_32>()) == Zero<UInt_32>())
            {
                continue;
            }
            const auto litWeight = throughAir(
                    spectralContext, intersection.vertex, convert<Float4>(aos(directions, lane)),
                    shutterDistances[lane],
                    traceTo(convert<Float4>(aos(directions, lane)), shutterDistances[lane])
                )
                * reflectancePowers[static_cast<ASizeT>(sampleBounces[lane])]
                * goboShare(coloredGobo, convert<Float4>(aos(goboColors, lane)), spectralContext)
                * spectral::SpectralVector(wayWeights[lane]);
            reflected += litWeight * diffuseShareOf(fresnel, diffuseTerms, lane);
            if (glossy)
            {
                reflectedHighlight += litWeight * fresnel.reflectanceOf(fresnelTerms[lane]) * compensation
                    * spectral::SpectralVector(highlightWeights[lane]);
            }
        }
        lighting.diffuse += radiance * reflected;
        if (glossy)
        {
            lighting.specular += radiance * reflectedHighlight;
        }
    }

    void SceneShader::sampleSurfaceLight(
        const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff, const Float roughness,
        const brdf::SpecularFresnel& fresnel, const Lobe& lobe, const SceneIntersection& intersection,
        const spectral::SpectralVector& compensation, const ASizeT lightIndex,
        const LightInfo& light, const ASizeT maxSamples, const ASizeT firstSamples, const ASizeT glossyRays,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics, LightShading& lighting
    ) const noexcept
    {
        constexpr UInt_32 SeedOffset = 0x1000u;
        // the seeds of the variable that picks a facet of a tree of them, beyond those of the rays into the lights'
        // middles
        constexpr UInt_32 PickSeedOffset = 0xe000u;

        const auto& spectralContext = *incidentRay.spectralContext;
        const auto N = intersection.smoothedNormal;
        const SurfaceLightView view(light, intersection.vertex, N);
        const auto& radiance = spectralContext.lightEmittance[lightIndex];
        // an image on the form, whose factor the samples carry at the points where their rays meet it
        const auto* const lightSurface = light.surface.get();
        const auto coloredSurface = lightSurface && lightSurface->isColored();
        const auto plainRadianceMax = spectral::spectralMax(radiance.data);
        const auto radianceMax = lightSurface ? plainRadianceMax * lightSurface->radianceBound() : plainRadianceMax;
        // the diffuse reflection without shadows (Lambert: the irradiance / pi) bounds what the light adds
        const auto visible = [&](const Float litFraction)
        {
            return !(litFraction * view.projectedSolidAngle * ReciprocalPi<Float>() * radianceMax
                     < x(adaptedVisibilityCutoff));
        };
        if (!(view.projectedSolidAngle > Zero<Float>()) || !visible(One<Float>()))
        {
            return;
        }

        const auto glossy = fresnel.reflects() && roughness > brdf::MirrorRoughness;

#ifndef DISABLE_SHADOWING
        auto shadowRay = RayCast(
            Ray(intersection.vertex), incidentRay.rayCast.cullingMask,
            Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
            Zero<Float>()
        );
#endif
        // ending just before the light's surface: the emitter object itself hides only the points behind it
        const auto traceTo = [&](const Float4& direction, const Float distance)
        {
#ifdef DISABLE_SHADOWING
            return One<spectral::SpectralVector>();
#else
            shadowRay.ray.setDirection(direction);
            shadowRay.maxDistance = distance - distance * static_cast<Float>(1e-3);
            return computeLitAreaFraction(
                shadowRay, intersection, lightIndex, spectralContext, shadowCache, statistics
            );
#endif
        };

        // the samples 8 at a time: their directions, distances, cosines and weights and the highlight's BRDF terms in
        // SIMD lanes
        Float3x8 directions;
        Float8 distances;
        Float8 NoLs;
        brdf::SpecularFresnel::AlbedoTerms diffuseTerms;
        Float8 irradianceWeights;
        // the lit share's denominator: those times the weights of the points' facets
        Float8 shareWeights;
        brdf::SpecularFresnel::AngularTerms fresnelTerms;
        Float8 highlightWeights;
        // the lanes whose points light the surface, as bits
        auto weighted = Zero<Int_32>();

        if (maxSamples == Zero<ASizeT>())
        {
            // the same points of the light everywhere: a tree's facets by a variable of their own
            const auto offset = sequenceOffset2D(Zero<UInt_32>());
            const auto fixedPoints = [&](const ASizeT first)
            {
                Float8 xiX, xiY;
                sequencePoints2D(offset, first, xiX, xiY);
                return view.sample(
                    xiX, xiY, view.picks() ? sequencePoints1D(Zero<UInt_32>(), first) : Zero<Float8>()
                );
            };
            // the irradiance without shadows, of a tree of facets the mean of what those points bring
            auto projectedSolidAngle = view.projectedSolidAngle;
            if (view.estimated)
            {
                auto brought = Zero<Float8>();
                for (auto first = Zero<ASizeT>(); first < SurfaceHighlightPoints; first += Float3x8::SIZE_SOA)
                {
                    const auto points = fixedPoints(first);
                    brought += max(dot(points.directions, convert<Float3>(N)), Zero<Float8>()) * points.solidAngles;
                }
                projectedSolidAngle = horizontalSum(brought) / static_cast<Float>(SurfaceHighlightPoints);
            }
            // one ray to the light's position, up to where it enters the form, or through a ring's hole
            const auto toCenter = zeroW(light.position - intersection.vertex);
            const auto centerDistance = length3(toCenter);
            const auto L = toCenter / centerDistance;
            const auto entry = min(light.form->distance(-toCenter, L), centerDistance);
            // an image's factor where that ray meets the form for the whole light, or through a ring's hole at the
            // fixed point that lights the most
            auto imageShare = One<spectral::SpectralVector>();
            if (lightSurface && entry < centerDistance)
            {
                imageShare = surfaceShare(light, L * Float4(entry) - toCenter, -L, spectralContext);
            }
            else if (lightSurface)
            {
                const auto points = fixedPoints(Zero<ASizeT>());
                const auto lane = argmax(points.solidAngles);
                const auto toPoint = convert<Float4>(aos(points.directions, lane));
                imageShare = surfaceShare(
                    light, toPoint * Float4(points.distances[lane]) - toCenter, -toPoint, spectralContext
                );
            }
            const auto arrived = throughAir(spectralContext, intersection.vertex, L, entry, traceTo(L, entry));
            const auto litFraction = lightSurface
                ? arrived * imageShare * spectral::SpectralVector(projectedSolidAngle)
                : arrived * spectral::SpectralVector(projectedSolidAngle);
            lighting.diffuse += radiance * (litFraction * diffuseShare(fresnel, roughness, dot3(N, L)));
            if (!glossy)
            {
                return;
            }

            // the point nearest to the reflected direction among the same ones everywhere, and the solid angle of all
            auto nearestCosine = NegativeOne<Float>();
            auto nearestDirection = L;
            auto solidAngle = Zero<Float>();
            for (auto first = Zero<ASizeT>(); first < SurfaceHighlightPoints; first += Float3x8::SIZE_SOA)
            {
                const auto points = fixedPoints(first);
                solidAngle += horizontalSum(points.solidAngles) / static_cast<Float>(SurfaceHighlightPoints);
                const auto cosines = select(
                    points.solidAngles > Zero<Float8>(),
                    dot(points.directions, convert<Float3>(intersection.reflectedDirection)), NegativeOne<Float8>()
                );
                const auto lane = argmax(cosines);
                if (max(cosines) > nearestCosine)
                {
                    nearestCosine = max(cosines);
                    directions = points.directions;
                    nearestDirection = convert<Float4>(aos(directions, lane));
                }
            }
            // the form as a sphere of its solid angle, widening the lobe as a sphere light does, and the normalization
            // keeping the energy (Karis 2013)
            const auto spread = spreadOf(solidAngle);
            const auto from = highlightFrom(lobe, nearestDirection, spread);
            lighting.specular += radiance
                * (litFraction * fresnel.reflectance(Float4(from.fresnelCosine)) * compensation
                   * spectral::SpectralVector(from.value * lobe.spreadNormalization(spread)));
            return;
        }

        const auto samples = areaLightSamples(maxSamples, incidentRay.visibilityIndex);
        const auto seed = deriveSeed(incidentRay.strataSeed, SeedOffset + static_cast<UInt_32>(lightIndex));
        const auto sequenceOffset = sequenceOffset2D(seed);
        // only a tree of facets takes the third variable: its seed isn't hashed for the other lights
        const auto picks = view.picks();
        const auto pickSeed =
            picks ? deriveSeed(incidentRay.strataSeed, PickSeedOffset + static_cast<UInt_32>(lightIndex))
                  : Zero<UInt_32>();

        // the rays weighed by the irradiance from their points: the lit share of the irradiance without shadows. The
        // highlight is their mean BRDF times that irradiance (light sampling), each weighed against the glossy rays by
        // the density of its direction.
        auto lit = Zero<spectral::SpectralVector>();
        auto coupledLit = Zero<spectral::SpectralVector>();
        auto weights = Zero<Float>();
        auto highlight = Zero<spectral::SpectralVector>();
        // the rays taken: all, or the first ones where they agree (firstSamples) and give no highlight, whose BRDF
        // varies over the light's points. A tree of facets, whose light is the mean of what its points bring, and a
        // surface that falls off towards its edge take the other points as the first ones were, without their rays,
        // where these reached the light; a hidden light brings nothing, whatever its points.
        const auto fallsOff = lightSurface && lightSurface->onlyFallsOff();
        auto agreement = ShadowAgreement();
        auto taken = samples;
        auto agreed = false;
        auto surfacePeaks = One<Float8>();
        auto surfaceColors = Float3x8(One<Float3>());
        for (auto sample = Zero<ASizeT>(); sample < samples; ++sample)
        {
            // (an image's factors differ by the point: no early stop)
            if (sample == firstSamples && sample > Zero<ASizeT>() && !glossy && (!lightSurface || fallsOff)
                && agreement.unanimous())
            {
                if (!agreement.lit || !(view.estimated || fallsOff))
                {
                    taken = sample;
                    break;
                }
                agreed = true;
            }
            const auto lane = sample % Float3x8::SIZE_SOA;
            if (lane == Zero<ASizeT>())
            {
                Float8 xiX, xiY;
                const auto index = stratifiedIndex(incidentRay.stratum, samples, sample);
                sequencePoints2D(sequenceOffset, index, xiX, xiY);
                const auto [pointDirections, pointDistances, pointSolidAngles, pointWeights] = view.sample(
                    xiX, xiY, picks ? sequencePoints1D(pickSeed, index) : Zero<Float8>(), samples - sample
                );
                const auto pointNoL = dot(pointDirections, convert<Float3>(N));
                directions = pointDirections;
                distances = pointDistances;
                NoLs = pointNoL;
                diffuseTerms = diffuseShareTerms(fresnel, roughness, NoLs);
                irradianceWeights = pointNoL * pointSolidAngles;
                shareWeights = irradianceWeights * pointWeights;
                weighted = static_cast<Int_32>(isNegative(irradianceWeights > Zero<Float8>()));
                if (lightSurface)
                {
                    const auto factors = lightSurface->factorsAt(
                        light,
                        multiplyAdd(
                            pointDirections, pointDistances,
                            Float3x8(convert<Float3>(intersection.vertex - light.position))
                        ),
                        -pointDirections, takenLanes(weighted, samples - sample)
                    );
                    surfacePeaks = factors.peaks;
                    surfaceColors = factors.colors;
                }
                if (glossy)
                {
                    const auto DG = lobe.value(pointDirections, Zero<Float>());
                    const auto misWeights =
                        glossyRays > Zero<ASizeT>()
                            ? powerHeuristic(
                                static_cast<Float>(samples),
                                One<Float8>() / max(pointSolidAngles, Float8(Epsilon<Float>() * Epsilon<Float>())),
                                static_cast<Float>(glossyRays),
                                glossyRayPdf(
                                    intersection, lobe, pointDirections, pointNoL,
                                    dot(pointDirections, convert<Float3>(intersection.surfaceNormal))
                                )
                            )
                            : One<Float8>();
                    fresnelTerms = fresnel.angularTerms(lobe.fresnelCosines(pointDirections));
                    highlightWeights = DG * misWeights;
                }
            }
            const auto weight = irradianceWeights[lane];
            if ((weighted & (One<Int_32>() << lane)) == Zero<Int_32>())
            {
                continue;
            }
            weights += shareWeights[lane];
            // a black texel takes no ray
            if (lightSurface && !(surfacePeaks[lane] > Zero<Float>()))
            {
                continue;
            }
            auto rayFraction =
                agreed ? (agreement.lit ? One<spectral::SpectralVector>() : Zero<spectral::SpectralVector>())
                       : traceTo(convert<Float4>(aos(directions, lane)), distances[lane]);
            agreement.add(rayFraction);
            ARCH_INLINE_CALLS rayFraction = throughAir(
                spectralContext, intersection.vertex, convert<Float4>(aos(directions, lane)), distances[lane],
                rayFraction
            );
            const auto litWeight = lightSurface
                ? rayFraction
                    * goboShare(coloredSurface, convert<Float4>(aos(surfaceColors, lane)), spectralContext)
                    * spectral::SpectralVector(weight * surfacePeaks[lane])
                : rayFraction * spectral::SpectralVector(weight);
            lit += litWeight;
            coupledLit += litWeight * diffuseShareOf(fresnel, diffuseTerms, lane);
            if (glossy)
            {
                highlight += litWeight * fresnel.reflectanceOf(fresnelTerms[lane]) * compensation
                    * spectral::SpectralVector(highlightWeights[lane]);
            }
        }
        if (!(weights > Zero<Float>()))
        {
            return;
        }
        if (view.estimated)
        {
            // the samples' mean: what each brings is its cosine times its solid angle
            const auto perSample = One<Float>() / static_cast<Float>(samples);
            if (glossy)
            {
                lighting.specular += radiance * (highlight * spectral::SpectralVector(perSample));
            }
            if (!(spectral::spectralMax(lit) * perSample * ReciprocalPi<Float>() * radianceMax
                  < x(adaptedVisibilityCutoff)))
            {
                lighting.diffuse += radiance * (coupledLit * spectral::SpectralVector(perSample));
            }
            return;
        }

        // the highlight stays even where the cutoff drops the diffuse light: the glossy rays left this light's share
        // to it (lightPointDensity)
        if (glossy)
        {
            lighting.specular +=
                radiance * (highlight * spectral::SpectralVector(One<Float>() / static_cast<Float>(taken)));
        }
        if (visible(spectral::spectralMax(lit) / weights))
        {
            lighting.diffuse +=
                radiance * (coupledLit * spectral::SpectralVector(view.weightedSolidAngle / weights));
        }
    }

    Float4 SceneShader::adaptedVisibilityCutoff(const Float visibilityCutoff, const Float importance) noexcept
    {
        return Float4(visibilityCutoff / importance);
    }

    spectral::Spectrum SceneShader::sunlight(
        const Raytrace& incidentRay, const SceneIntersection& intersection, const Daylight& daylight,
        PerLightShadowCache::ShadowCacheType& shadowCache, StatisticsCookie& statistics
    ) const noexcept
    {
        auto irradiance = spectral::Spectrum::zero();
        for (auto index = Zero<ASizeT>(); index < daylight.suns.size(); ++index)
        {
            const auto sun = daylight.sun(index);
            const auto cosine = dot3(sun.direction, intersection.smoothedNormal);
            if (!(cosine > Zero<Float>()) || !(dot3(sun.direction, intersection.surfaceNormal) > Zero<Float>())
                || !(spectral::spectralMax(sun.irradiance) > Zero<Float>()))
            {
                continue;
            }
            const auto passed = daylight.passedTo(intersection.vertex, index, sun.passed);
            if (!(passed > Zero<Float>()))
            {
                continue;
            }
            const auto shadowRay = RayCast(
                Ray(intersection.vertex, sun.direction), incidentRay.rayCast.cullingMask,
                Size2(reinterpret_cast<ASizeT>(intersection.object), reinterpret_cast<ASizeT>(intersection.node)),
                std::numeric_limits<Float>::max()
            );
            // the shadow cache's slot after the lights', the environment's, which takes no samples then
            const auto lit = throughAir(
                *incidentRay.spectralContext, shadowRay,
                computeLitAreaFraction(
                    shadowRay, intersection, lights.size(), *incidentRay.spectralContext, shadowCache, statistics
                )
            );
            irradiance += sun.irradiance * (lit * spectral::SpectralVector(cosine * passed));
        }
        return irradiance;
    }

    ASizeT SceneShader::areaLightSamples(const ASizeT maxSamples, const Float visibilityIndex) noexcept
    {
        const auto samplesLimit = static_cast<Float>(maxSamples);
        return static_cast<ASizeT>(
            clamp(vectorization::ceil(samplesLimit * visibilityIndex), One<Float>(), samplesLimit)
        );
    }

    SceneShader::LightPointDensity SceneShader::lightPointDensity(
        const LightInfo& light, const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
        const SceneIntersection& intersection, const Float4& toPoint
    ) const noexcept
    {
        return lightPointDensity(
            lightPointSampler(light, incidentRay, adaptedVisibilityCutoff, intersection), toPoint
        );
    }

    ASizeT SceneShader::lightIndexOf(const LightInfo& light) const noexcept
    {
        // the place the light knows (a hit on a glowing object asks per ray: the Procedural scene has 629 lights)
        if (light.index < lights.size() && lights[light.index].get() == &light)
        {
            return light.index;
        }
        auto index = Zero<ASizeT>();
        while (index < lights.size() && lights[index].get() != &light)
        {
            ++index;
        }
        return index;
    }

    SceneShader::LightPointSampler SceneShader::lightPointSampler(
        const LightInfo& light, const Raytrace& incidentRay, const Float4& adaptedVisibilityCutoff,
        const SceneIntersection& intersection
    ) const noexcept
    {
        auto sampler = LightPointSampler{
            spectral::Spectrum::zero(), intersection.vertex, std::nullopt, std::nullopt, std::nullopt, std::nullopt, {},
            nullptr, nullptr, false, false
        };
        const auto lightIndex = lightIndexOf(light);
        // a point light has no emitter that lights, nor a spot's point emitter
        if (lightIndex == lights.size()
            || !(light.isBox() || light.isForm() || isPatchLight(light) || light.radius > Zero<Float>()))
        {
            return sampler;
        }
        sampler.light = &light;
        sampler.spectralContext = incidentRay.spectralContext;
        const auto& emittance = incidentRay.spectralContext->lightEmittance[lightIndex];
        // seen from inside its object, the intersection gets no highlight (its normal faces away from the viewer)
        const auto seenFromOutside = x(intersection.smoothedNdotI) < Zero<Float>();

        if (isSurfaceLight(light))
        {
            sampler.view.emplace(light, intersection.vertex, intersection.smoothedNormal);
            sampler.radiance = emittance;
            // sampleSurfaceLight's test whether to sample the light
            const auto bound = sampler.view->projectedSolidAngle;
            sampler.sampled = seenFromOutside && bound > Zero<Float>()
                && !(bound * ReciprocalPi<Float>() * (spectral::spectralMax(emittance.data) * radianceBoundOf(light))
                     < x(adaptedVisibilityCutoff));
            return sampler;
        }
        if (isOutlinedLight(light))
        {
            sampler.patch.emplace(light, intersection.vertex, intersection.smoothedNormal);
            sampler.radiance = emittance;
            // samplePatchLight's test whether to sample the light
            const auto& patch = *sampler.patch;
            const auto radianceBound = spectral::spectralMax(emittance.data) * radianceBoundOf(light);
            sampler.sampled = seenFromOutside && patch.totalArea > Zero<Float>()
                && !(patch.projectedSolidAngle * ReciprocalPi<Float>() * radianceBound
                     < x(adaptedVisibilityCutoff));
            return sampler;
        }
        if (isAreaSpot(light))
        {
            const auto& spot = *light.spot;
            sampler.patch.emplace(light, intersection.vertex, intersection.smoothedNormal);
            sampler.radiance = emittance;
            sampler.reflectance = spot.hasReflector()
                                      ? incidentRay.spectralContext->hullReflectanceOf(spot).data
                                      : Zero<spectral::SpectralVector>();
            sampler.spectralContext = incidentRay.spectralContext;
            // samplePatchLight's tests whether to sample the light: its parts, a mirrored hull's traced bounces
            const auto& patch = *sampler.patch;
            const auto reflectanceMax = spectral::spectralMax(sampler.reflectance);
            const auto exactBound = patchIrradianceBound(patch, reflectanceMax);
            const auto tracedBound = tracedIrradianceBound(
                spot, zeroW(intersection.vertex - light.position), patch.height, intersection.smoothedNormal,
                reflectanceMax
            );
            const auto visible = [&](const Float bound)
            {
                return !(bound * ReciprocalPi<Float>() * spectral::spectralMax(emittance.data)
                         < x(adaptedVisibilityCutoff));
            };
            sampler.sampled =
                seenFromOutside && patch.totalArea > Zero<Float>() && visible(exactBound + tracedBound);
            sampler.traced = seenFromOutside && tracedBound > Zero<Float>() && visible(tracedBound);
            return sampler;
        }

        if (!light.isBox())
        {
            sampler.cap.emplace(light, intersection.vertex);
            sampler.radiance = emittance * sphereLightRadianceScale(light);
            // sampleSphereLight's test whether to sample the light
            sampler.sampled =
                seenFromOutside && pointLightIncidence(light, intersection, adaptedVisibilityCutoff).lit;
            return sampler;
        }

        sampler.faces.emplace(light, intersection.vertex, intersection.smoothedNormal);
        sampler.radiance = emittance;
        // sampleBoxLight's test whether to sample the light
        const auto& faces = *sampler.faces;
        sampler.sampled = seenFromOutside && faces.area > Zero<Float>()
            && !(faces.projectedSolidAngle * ReciprocalPi<Float>()
                     * (spectral::spectralMax(emittance.data) * radianceBoundOf(light))
                 < x(adaptedVisibilityCutoff));
        return sampler;
    }

    SceneShader::LightPointDensity SceneShader::lightPointDensity(
        const LightPointSampler& sampler, const Float4& toPoint
    ) noexcept
    {
        const auto noLight = LightPointDensity{false, Zero<Float>(), spectral::Spectrum::zero()};
        if (!sampler.light)
        {
            return noLight;
        }
        const auto& light = *sampler.light;
        if (sampler.cap)
        {
            // on the sphere, which an emitter moved away from its light isn't
            if (const auto fromCenter = length3(sampler.vertex + toPoint - light.position);
                vectorization::abs(fromCenter - light.radius)
                > static_cast<Float>(1e-3) * light.radius + static_cast<Float>(1e-4))
            {
                return noLight;
            }
            return {true, sampler.sampled ? sampler.cap->solidAnglePdf(toPoint) : Zero<Float>(), sampler.radiance};
        }

        if (sampler.patch || sampler.view)
        {
            return light.isSpot() ? spotPointDensity(sampler, toPoint) : shapePointDensity(sampler, toPoint);
        }

        // the face of the point among those that emit towards the intersection: on its plane, inside its rectangle
        const auto& faces = *sampler.faces;
        const auto distanceSquared = dot3(toPoint, toPoint);
        const auto distance = vectorization::sqrt(distanceSquared);
        const auto tolerance = static_cast<Float>(1e-3) * max(distance, One<Float>());
        for (auto face = Zero<ASizeT>(); face < faces.faceCount; ++face)
        {
            const auto& f = faces.faces[face];
            // the offset from the face's center along its normal and its tangents at once (the face's frame as the
            // rows of a matrix), against the tolerance and the tangents' lengths with it
            const auto frame = MFloat4x4(f.normal, f.tangentU, f.tangentV, Zero<Float4>());
            const auto lengths = vectorization::sqrt(frame * f.tangentU + frame * f.tangentV);
            const auto reach = blend<true, false, false, false>(
                lengths * (lengths + Float4(tolerance)), Float4(tolerance)
            );
            if (anyTrue3(abs(frame * (toPoint - f.center)) > reach))
            {
                continue;
            }
            const auto cosine = -dot3(f.normal, toPoint) / distance;
            // an image's factor there, as the shadow rays take it
            const auto radiance = light.surface
                ? sampler.radiance
                    * surfaceShare(
                        light, sampler.vertex + toPoint - light.position, -toPoint / distance, *sampler.spectralContext
                    )
                : sampler.radiance;
            if (!sampler.sampled || !(cosine > Zero<Float>()))
            {
                return {true, Zero<Float>(), radiance};
            }
            // with a table of its images' brightness, half of the points are its own
            if (light.surface && light.surface->spreadsByImages())
            {
                const auto perArea =
                    Half<Float>() * (One<Float>() / faces.area + tableDensity(light, sampler.vertex + toPoint));
                return {true, distanceSquared / cosine * perArea, radiance};
            }
            return {true, distanceSquared / (cosine * faces.area), radiance};
        }
        return noLight;
    }

    SceneShader::LightPointDensity SceneShader::shapePointDensity(
        const LightPointSampler& sampler, const Float4& toPoint
    ) noexcept
    {
        const auto& light = *sampler.light;
        // on the shape where it glows towards the ray (an emitter moved away from its light isn't)
        const auto distance = length3(toPoint);
        const auto direction = toPoint / distance;
        const auto tolerance = static_cast<Float>(1e-3) * max(distance, One<Float>());
        const auto glows = light.isForm()
            ? light.form->glowsAt(sampler.vertex - light.position, direction, distance, tolerance)
            : light.shape->glowsAt(sampler.vertex + toPoint - light.position, direction, tolerance);
        if (!glows)
        {
            return {false, Zero<Float>(), spectral::Spectrum::zero()};
        }
        // a photometric opening's or a surface's radiance towards the hit, as the shadow rays take it
        const auto radiance =
            light.isPhotometric()
                ? sampler.radiance * spectral::SpectralVector(light.photometric->radianceFactor(-direction))
            : light.surface
                ? sampler.radiance
                    * surfaceShare(
                        light, sampler.vertex + toPoint - light.position, -direction, *sampler.spectralContext
                    )
                : sampler.radiance;
        if (sampler.view)
        {
            return {true, sampler.sampled ? sampler.view->density(toPoint) : Zero<Float>(), radiance};
        }
        const auto& patch = *sampler.patch;
        // the density of the shadow rays' outline there: where the direction meets the outline's plane
        const auto cosine = -dot3(direction, patch.normal);
        if (!sampler.sampled || !(cosine > Zero<Float>()))
        {
            return {true, Zero<Float>(), radiance};
        }
        const auto toPlane = patch.height / cosine;
        const auto onPlane = direction * toPlane - patch.origin;
        const auto outlineDensity = patch.contains(dot3(onPlane, patch.tangentU), dot3(onPlane, patch.tangentV))
            ? sqr(toPlane) / (cosine * patch.totalArea)
            : Zero<Float>();
        if (light.surface && light.surface->spreadsByImages())
        {
            // half of the points by the table of its images' brightness
            const auto tableDensity =
                tableDirectionDensity(light, sampler.vertex + toPoint - light.position, direction, distance);
            return {true, Half<Float>() * (outlineDensity + tableDensity), radiance};
        }
        return {true, outlineDensity, radiance};
    }

    SceneShader::LightPointDensity SceneShader::spotPointDensity(
        const LightPointSampler& sampler, const Float4& toPoint
    ) noexcept
    {
        const auto& light = *sampler.light;
        const auto& spot = *light.spot;
        const auto& patch = *sampler.patch;
        // on the opening: in the shutter's plane, inside its outline (an emitter moved away from its light isn't)
        const auto distance = length3(toPoint);
        const auto tolerance = static_cast<Float>(1e-3) * max(distance, One<Float>());
        const auto fromShutter = sampler.vertex + toPoint - light.position;
        const auto onOpening = spot.shutterCoordinates(fromShutter);
        if (vectorization::abs(z(onOpening)) > tolerance || !spot.withinShutter(onOpening, tolerance))
        {
            return {false, Zero<Float>(), spectral::Spectrum::zero()};
        }

        // the emitter seen through it (past the barn doors, bent by the lens, through a mirrored hull's bounces), the
        // black hull elsewhere
        const auto direction = toPoint / distance;
        const auto view = spot.openingView(fromShutter, direction, sampler.vertex - light.position);
        if (!(view.factor > Zero<Float>()))
        {
            return {true, Zero<Float>(), spectral::Spectrum::zero()};
        }
        const auto radiance =
            sampler.radiance * openingShare(spot, view, sampler.reflectance, *sampler.spectralContext);

        // the density of the shadow rays' part of the opening there: the direct part's and the images' together, the
        // traced bounces' the whole opening's; none where they don't reach
        const auto cosine = -dot3(direction, patch.normal);
        const auto traced = view.bounces > spot.untracedBounces();
        const auto sampled = traced ? sampler.traced
                                    : sampler.sampled
                && patch.containingBounces(x(onOpening), y(onOpening)) == static_cast<int>(view.bounces);
        if (!sampled || !(cosine > Zero<Float>()))
        {
            return {true, Zero<Float>(), radiance};
        }
        const auto area = traced ? spot.shutterArea() : patch.totalArea;
        return {true, sqr(distance) / (cosine * area), radiance};
    }

    spectral::SpectralVector SceneShader::surfaceShare(
        const LightInfo& light, const Float4& fromCenter, const Float4& toward, const SpectralContext& spectralContext
    ) noexcept
    {
        const auto& lightSurface = *light.surface;
        const auto factor = lightSurface.factorAt(light, zeroW(fromCenter), toward);
        return goboShare(lightSurface.isColored(), zeroW(factor), spectralContext) * spectral::SpectralVector(w(factor));
    }

    spectral::SpectralVector SceneShader::openingShare(
        const SpotLightGeometry& spot, const SpotLightGeometry::OpeningView& view,
        const spectral::SpectralVector& hullReflectance, const SpectralContext& spectralContext
    ) noexcept
    {
        auto share = goboShare(spot.hasColoredGobo(), view.goboColor, spectralContext)
            * spectral::SpectralVector(view.factor);
        for (auto bounce = Zero<ASizeT>(); bounce < view.bounces; ++bounce)
        {
            share *= hullReflectance;
        }
        return share;
    }

    Float4 SceneShader::lambertDiffuseIntensity(const Float4& lightDirection, const Float4& normal) noexcept
    {
        return dotv(normal, lightDirection);
    }

    Float4 SceneShader::inverseSquareIntensity(const Float4& lightDistance, const Float4& diffuseIntensity) noexcept
    {
        return diffuseIntensity / (lightDistance * lightDistance);
    }
}
