#include "raytracing/shading/fog/scatter_in_fog.h"
#include "../../../stdafx.h"

#include "raytracing/common/StatisticsCookie.h"
#include "raytracing/shading/EnvironmentPortals.h"
#include "raytracing/shading/PortalView.h"
#include "raytracing/shading/Raytrace.h"
#include "raytracing/shading/SceneShader.h"
#include "raytracing/shading/SpectralContext.h"
#include "raytracing/shading/fog/FogCache.h"
#include "raytracing/shading/fog/FogWay.h"
#include "raytracing/shading/fog/LightFluence.h"
#include "raytracing/shading/fog/PortalShafts.h"
#include "raytracing/shading/fog/PrimaryFog.h"
#include "raytracing/shading/shaders/EnvironmentLight.h"

#include <shading/henyey_greenstein.h>
#include <shading/sampling.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <optional>
#include <span>

namespace raytracer
{
    namespace
    {
        // The fog's sample sequences, apart from the hits': the place on the ray and its light, the points of the
        // lights, the pick among them
        constexpr UInt_32 WaySeed = 0x9000u;
        constexpr UInt_32 PickSeed = 0x9003u;
        constexpr UInt_32 LightPointSeed = 0x9001u;
        constexpr UInt_32 LightPickSeed = 0x9002u;

        // The golden ratio's fraction: the sub-samples of a pixel shift their places on the ray by it, so that any
        // number of them in a row spreads evenly
        constexpr auto GoldenFraction = static_cast<Float>(0.6180339887);

        // The share of the environment's samples that go through the portals a point sees, and at most how much of the
        // other light's samples per the likely ones' look for the sun where no portal lets it in. The rest finds what
        // comes through openings without portals
        constexpr auto PortalShare = static_cast<Float>(0.875);
        constexpr auto DoubtfulShare = static_cast<Float>(0.125);

        // How many of the diffuse rays look for the light in the fog, per the share of light that the fog on their way
        // scatters
        constexpr auto DiffuseRaysShare = static_cast<Float>(2);

        // How many lights a diffuse ray takes into its choice
        constexpr auto DiffuseRaysLights = 2;

        // A glowing object's halo shows from this share of the visibility cutoff on, and whole from twice that on: far
        // below a step of the image's 256
        constexpr auto GlowCutoff = static_cast<Float>(0.25);

        // From this many lights on, a ray takes rows only for those that may show in the pixel, whose light is this
        // many times the glowing objects' cutoff or more, and picks among the others
        constexpr ASizeT ManyLights = 64;
        constexpr auto FaintLight = static_cast<Float>(2);

        // The largest place within a stratum
        constexpr auto BelowOne = static_cast<Float>(0.99999994);

        [[nodiscard]] Float fraction(const Float value) noexcept
        {
            return value - std::floor(value);
        }

        // 8 points along a ray and what the fog scatters there
        class ScatterPoints
        {
        public:
            Float3x8 points;
            // what the fog lets pass from the points to the ray's origin
            Float8 transmittances;

            ScatterPoints(
                const Fog& fogIn, const FogContext& contextIn, const FogWay& way, const Ray& ray,
                const Float8& distances
            ) noexcept
                : points(multiplyAdd(
                      Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin))
                  )),
                  transmittances(way.transmittances(distances)), fog(fogIn), context(contextIn),
                  direction(ray.direction)
            {
                for (auto index = Zero<ASizeT>(); index < fogIn.count(); ++index)
                {
                    densities[index] = way.densities(index, distances);
                }
            }

            // The share of the light from the directions (one per point) that a volume scatters towards the ray's
            // origin, per length and solid angle, without its albedo
            [[nodiscard]] Float8 scattering(const ASizeT index, const Float3x8& toLights) const noexcept
            {
                return densities[index]
                    * henyeyGreenstein(
                           dot(toLights, convert<Float3>(direction)), Float8(fog.volume(index).anisotropy)
                    );
            }

            // The environment's direction for the point in the lane, one of 8 by how the fog there scatters its light:
            // the light from there per density of that pick is the fluence. brightness: about the light from each per
            // its density
            [[nodiscard]] Float4 pickDirection(
                const Float3x8& candidates, const Float8& candidateDensities, const Float8& brightness,
                const ASizeT lane, const Float pick, Float& perDensity
            ) const noexcept
            {
                auto weights = Zero<Float8>();
                const auto cosines = dot(candidates, convert<Float3>(direction));
                for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
                {
                    weights += Float8(densities[index][lane] * context.meanAlbedos[index])
                        * henyeyGreenstein(cosines, Float8(fog.volume(index).anisotropy));
                }
                weights = select(candidateDensities > Zero<Float8>(), weights * brightness, Zero<Float8>());
                const auto sum = horizontalSum(weights);
                auto left = pick * sum;
                auto picked = argmax(weights);
                for (auto candidate = Zero<ASizeT>(); candidate < Float8::SIZE; ++candidate)
                {
                    if (left < weights[candidate])
                    {
                        picked = candidate;
                        break;
                    }
                    left -= weights[candidate];
                }
                perDensity = weights[picked] > Zero<Float>()
                    ? sum / (static_cast<Float>(Float8::SIZE) * weights[picked] * candidateDensities[picked])
                    : Zero<Float>();
                return convert<Float4>(aos(candidates, picked));
            }

        private:
            const Fog& fog;
            const FogContext& context;
            Float4 direction;
            std::array<Float8, Fog::MaxVolumes> densities;
        };

        // The light that arrives at a block of points and goes on along the ray
        class ScatteredLight
        {
        public:
            ScatteredLight(
                const SceneShader& sceneIn, const Raytrace& raytraceIn, const ASizeT samplesIn, FogCache& cacheIn,
                StatisticsCookie& statisticsIn
            ) noexcept
                : scene(sceneIn), raytrace(raytraceIn), context(*raytraceIn.spectralContext), fog(*sceneIn.getFog()),
                  samples(samplesIn), cache(cacheIn), statistics(statisticsIn),
                  pointOffset(sequenceOffset2D(deriveSeed(raytraceIn.strataSeed, LightPointSeed))),
                  pickSeed(deriveSeed(raytraceIn.strataSeed, LightPickSeed))
            {
            }

            // Adds the light of the row's light at each of the points (the first count lanes), times the weights;
            // shadows: with a shadow ray each
            void add(
                const ScatterPoints& scatter, const std::array<const FogLight*, Float8::SIZE>& lights,
                const Float8& weights, const ASizeT firstSample, const ASizeT count, const bool shadows,
                spectral::Spectrum& sum
            ) const noexcept
            {
                Float3x8 directions;
                Float8 distances;
                std::array<spectral::SpectralVector, Float8::SIZE> brought;
                auto lit = Zero<UInt_32>();
                for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                {
                    const auto index = stratifiedIndex(raytrace.stratum, samples, firstSample + lane);
                    Float4 direction;
                    Float distance;
                    if (!arrives(scatter, *lights[lane], lane, index, direction, distance, brought[lane]))
                    {
                        continue;
                    }
                    lit |= One<UInt_32>() << lane;
                    directions.soaX[lane] = x(direction);
                    directions.soaY[lane] = y(direction);
                    directions.soaZ[lane] = z(direction);
                    distances[lane] = distance;
                }
                if (lit == Zero<UInt_32>())
                {
                    return;
                }
                const auto passed = weights * scatter.transmittances
                    * fog.transmittances(scatter.points, directions, distances);
                std::array<Float8, Fog::MaxVolumes> scattering;
                for (auto volume = Zero<ASizeT>(); volume < fog.count(); ++volume)
                {
                    scattering[volume] = scatter.scattering(volume, directions) * passed;
                }
                for (auto lanes = lit; lanes != Zero<UInt_32>(); lanes &= lanes - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(lanes));
                    auto scattered = Zero<spectral::SpectralVector>();
                    for (auto volume = Zero<ASizeT>(); volume < fog.count(); ++volume)
                    {
                        scattered +=
                            context.fog.albedos[volume].data * spectral::SpectralVector(scattering[volume][lane]);
                    }
                    // a branch: where the fog lets nothing pass, no shadow ray
                    if (!(spectral::spectralMax(scattered) > Zero<Float>()))
                    {
                        continue;
                    }
                    if (shadows)
                    {
                        brought[lane] *= scene.litFractionInAir(
                            convert<Float4>(aos(scatter.points, lane)), convert<Float4>(aos(directions, lane)),
                            distances[lane], raytrace.rayCast.cullingMask, lights[lane]->index, context,
                            cache.shadowCache, statistics
                        );
                    }
                    const auto from = convert<Float4>(aos(scatter.points, lane));
                    const auto direction = convert<Float4>(aos(directions, lane));
                    // (a branch: few lamps are as far away)
                    if (scene.airDims(from, direction, distances[lane], context))
                    {
                        brought[lane] *= scene.passedByAir(from, direction, distances[lane], context);
                    }
                    sum.data += brought[lane] * scattered;
                }
            }

        private:
            const SceneShader& scene;
            const Raytrace& raytrace;
            const SpectralContext& context;
            const Fog& fog;
            ASizeT samples;
            FogCache& cache;
            StatisticsCookie& statistics;
            UInt4_32 pointOffset;
            UInt_32 pickSeed;

            // 8 of the environment's directions at a point that may see portals: through these, as often as their share
            // says (by pick, in [0, 1)), or by its brightness. A direction through a portal counts among the former
            // alone, any other one (and one among the environment's peaks, which the portals' tables leave out) among
            // the latter, so that the light stays what it is without portals. brightness: the environment's towards
            // them per their density. (Counted in both kinds by the density of the mixture, as the surfaces' samples
            // are, the few directions of the latter kind through a window competed with 7 brighter ones that the walls
            // hide: rarely picked, they were specks a hundred times too bright.)
            [[nodiscard]] static Float3x8 directionsWithPortals(
                const EnvironmentLight& environment, const EnvironmentPortals& portals, const Float4& point,
                const Float8& xiX, const Float8& xiY, const Float pick, Float8& densities, Float8& brightness
            ) noexcept
            {
                const PortalView view(portals, blend<false, false, false, true>(point, One<Float4>()));
                if (!(view.share() > Zero<Float>()))
                {
                    return environment.sampleDirections(xiX, xiY, densities);
                }
                if (pick < PortalShare)
                {
                    const auto directions = view.sample(xiX, xiY, densities);
                    densities *= Float8(PortalShare);
                    brightness = select(
                        densities > Zero<Float8>(), environment.restDensity(directions) / densities, Zero<Float8>()
                    );
                    return directions;
                }
                const auto directions = environment.sampleDirections(xiX, xiY, densities);
                densities *= Float8(One<Float>() - PortalShare);
                const auto throughPortals = (view.density(directions) > Zero<Float8>())
                    & (environment.restDensity(directions) > Zero<Float8>());
                brightness = select(throughPortals, Zero<Float8>(), One<Float8>());
                return directions;
            }

            // The fluence that the light sends to the point in the lane, without shadows and fog, from one of its
            // points; false for none
            [[nodiscard]] bool arrives(
                const ScatterPoints& scatter, const FogLight& light, const ASizeT lane, const ASizeT index,
                Float4& direction, Float& distance, spectral::SpectralVector& fluence
            ) const noexcept
            {
                Float8 xiX, xiY;
                sequencePoints2D(pointOffset, index * Float8::SIZE, xiX, xiY);
                const auto pick = sequencePoint2D(pickSeed, index);
                if (light.environment)
                {
                    const auto& environment = *scene.environment();
                    Float8 densities;
                    auto brightness = One<Float8>();
                    const auto candidates = light.portals
                        ? directionsWithPortals(
                              environment, *light.portals, convert<Float4>(aos(scatter.points, lane)), xiX, xiY,
                              y(pick), densities, brightness
                          )
                        : environment.sampleDirections(xiX, xiY, densities);
                    Float perDensity;
                    direction = scatter.pickDirection(candidates, densities, brightness, lane, x(pick), perDensity);
                    distance = std::numeric_limits<Float>::max();
                    fluence = scene.sampleBackground(direction, context, Zero<Float>(), true).data
                        * spectral::SpectralVector(perDensity);
                    return perDensity > Zero<Float>();
                }

                // (a glowing object that is no light: beyond the environment's index)
                const auto firstGlow = scene.getLights().size() + One<ASizeT>();
                const auto glows = light.index >= firstGlow;
                const auto& lightInfo =
                    glows ? *scene.getGlows()[light.index - firstGlow] : *scene.getLights()[light.index];
                const auto& emittance =
                    glows ? context.fog.glowEmittance[light.index - firstGlow] : context.lightEmittance[light.index];
                const auto point = blend<false, false, false, true>(
                    convert<Float4>(aos(scatter.points, lane)), One<Float4>()
                );
                // (a mesh light's facets by a variable of its own)
                const auto xiPick = lightInfo.isForm() ? sequencePoints1D(pickSeed, index * Float8::SIZE)
                                                       : Zero<Float8>();
                const auto sample =
                    LightFluence::sample(lightInfo, light.traced, point, xiX, xiY, xiPick, x(pick));
                if (!(sample.factor > Zero<Float>()))
                {
                    return false;
                }
                direction = sample.direction;
                distance = sample.distance;
                fluence = emittance.data * spectral::SpectralVector(sample.factor);
                if (sample.colored)
                {
                    fluence *= SceneShader::colourShare(sample.color, context);
                }
                if (sample.bounces > Zero<ASizeT>())
                {
                    const auto reflectance = context.hullReflectanceOf(*lightInfo.spot).data;
                    for (auto bounce = Zero<ASizeT>(); bounce < sample.bounces; ++bounce)
                    {
                        fluence *= reflectance;
                    }
                }
                return true;
            }
        };
    }

    namespace
    {
        // The lights that a diffuse ray takes, by about how much they bring (systematic sampling): DiffuseRaysLights of
        // them on the mean, however many there are
        class LightPicks
        {
        public:
            // brought: a block for every 8 lights (FogCache)
            LightPicks(
                const FogLightLanes& lightsIn, const Ray& ray, const FogWay::Segments& segments, const Float random,
                const std::span<Float8> broughtIn
            ) noexcept
                : lights(lightsIn), brought(broughtIn), reached(random),
                  leastShare(std::min(LeastShare, LeastLights / static_cast<Float>(lights.size())))
            {
                for (auto first = Zero<ASizeT>(); first < lights.size(); first += Float8::SIZE)
                {
                    const auto brings = lights.brings(first, ray, segments);
                    brought[first / Float8::SIZE] = brings;
                    total += horizontalSum(brings);
                }
            }

            // In the lights' order: what the index-th counts for, 0 for one that isn't taken
            [[nodiscard]] Float take(const ASizeT index) noexcept
            {
                if (lights[index].distant)
                {
                    return One<Float>();
                }
                const auto share = clamp(
                    static_cast<Float>(DiffuseRaysLights) * brought[index / Float8::SIZE][index % Float8::SIZE] / total,
                    leastShare, One<Float>()
                );
                reached += share;
                if (reached < One<Float>())
                {
                    return Zero<Float>();
                }
                reached -= One<Float>();
                return One<Float>() / share;
            }

        private:
            // The least share of rays that take a light (what it brings is a guess: a spot's beam isn't seen in it), of
            // many lights the less, so that no more than about LeastLights are taken for it
            static constexpr auto LeastShare = static_cast<Float>(0.1);
            static constexpr auto LeastLights = static_cast<Float>(4);

            const FogLightLanes& lights;
            std::span<Float8> brought;
            Float reached;
            Float leastShare;
            Float total{};
        };

        // The lights that a ray takes in a fog of many: each that may show in the pixel, and of the others, each too
        // faint to be seen but together the glow of a whole city, some by about how much they bring (systematic
        // sampling), as much brighter
        class ShownLights
        {
        public:
            // How much of the light's row counts (0: no row), how much of what it expects, and what is expected without
            // it: that is the same whether the light is picked or not, so without noise
            struct Pick
            {
                Float row;
                Float expectedShare;
                Float expected;
            };

            // least: the light (FogLightLanes::brings) that a light needs to be taken always
            ShownLights(
                const FogLightLanes& lightsIn, const Ray& rayIn, const FogWay& wayIn,
                const FogWay::Segments& segmentsIn, const Float leastIn, const Float random
            ) noexcept
                : lights(lightsIn), ray(rayIn), way(wayIn), segments(segmentsIn), least(leastIn), reached(random)
            {
            }

            // In the lights' order
            [[nodiscard]] Pick take(const ASizeT index) noexcept
            {
                // (without samples only some of them are asked for)
                if (const auto first = index - index % Float8::SIZE; first != block)
                {
                    block = first;
                    const auto brings = lights.brings(first, ray, segments);
                    shows = brings / Float8(least);
                    expects = lights.expects(first, ray, way, brings);
                }
                const auto shown = shows[index % Float8::SIZE];
                if (lights[index].distant || !(shown < Two<Float>()))
                {
                    return {One<Float>(), One<Float>(), Zero<Float>()};
                }
                // (by and by, so that no edge shows between a row's expected light and the guess)
                const auto exact = std::max(shown - One<Float>(), Zero<Float>());
                const auto guess = (One<Float>() - exact) * expects[index % Float8::SIZE];
                const auto share = std::min(shown, One<Float>());
                reached += share;
                if (reached < One<Float>())
                {
                    return {Zero<Float>(), Zero<Float>(), guess};
                }
                reached -= One<Float>();
                return {One<Float>() / share, exact, guess};
            }

        private:
            const FogLightLanes& lights;
            const Ray& ray;
            const FogWay& way;
            const FogWay::Segments& segments;
            Float least;
            Float reached;
            // the lights that shows and expects are of: the 8 from this one on
            ASizeT block{std::numeric_limits<ASizeT>::max()};
            Float8 shows;
            Float8 expects;
        };
    }

    namespace
    {
        // The light of a ray without samples that the rows of its lights say, but for the distant ones: 8 rows at a
        // time, each with what the fog takes on the light's way to its brightest stratum
        [[nodiscard]] spectral::SpectralVector lightOfRows(
            const SceneShader& scene, const SpectralContext& spectralContext, const FogWay& way, const Ray& ray,
            const std::span<const FogRow> rows
        ) noexcept
        {
            const auto& context = spectralContext.fog;
            const auto origin = Float3x8(convert<Float3>(ray.origin));
            const auto direction = Float3x8(convert<Float3>(ray.direction));
            const auto& sceneLights = scene.getLights();
            auto light = Zero<spectral::SpectralVector>();
            FogRow::Lanes lanes;
            Float3x8 centers;
            auto brought = Zero<Float8>();
            std::array<const FogLight*, Float8::SIZE> lights;
            auto count = Zero<ASizeT>();
            const auto add = [&]
            {
                const auto distances =
                    clamp(lanes.at(Half<Float8>()).distances, Float8(way.from()), Float8(way.to()));
                const auto points = multiplyAdd(direction, distances, origin);
                const auto toLights = centers - points;
                const auto lengths =
                    vectorization::sqrt(max(dot(toLights, toLights), Float8(std::numeric_limits<Float>::min())));
                const auto directions = toLights / lengths;
                const auto arrives = brought * scene.getFog()->smoothTransmittances(points, directions, lengths);
                for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                {
                    const auto& fogLight = *lights[lane];
                    const auto glows = fogLight.index > sceneLights.size();
                    auto itsLight = arrives[lane];
                    if (fogLight.photometric)
                    {
                        itsLight *= sceneLights[fogLight.index]->photometric->factor(
                            -convert<Float4>(aos(directions, lane))
                        );
                    }
                    auto spectrum = (glows ? context.glows : context.lights).spectrumOf(fogLight)
                        * spectral::SpectralVector(itsLight);
                    const auto from = convert<Float4>(aos(points, lane));
                    const auto towards = convert<Float4>(aos(directions, lane));
                    if (scene.airDims(from, towards, lengths[lane], spectralContext))
                    {
                        spectrum *= scene.passedByAir(from, towards, lengths[lane], spectralContext);
                    }
                    light += spectrum;
                }
                count = Zero<ASizeT>();
            };
            for (const auto& row : rows)
            {
                if (row.light->distant)
                {
                    continue;
                }
                lanes.set(count, row, row.brightestOf(Zero<ASizeT>(), row.strata).stratum);
                centers.soaX[count] = x(row.light->center);
                centers.soaY[count] = y(row.light->center);
                centers.soaZ[count] = z(row.light->center);
                brought[count] = row.expected;
                lights[count] = row.light;
                if (++count == Float8::SIZE)
                {
                    add();
                }
            }
            if (count > Zero<ASizeT>())
            {
                // (the other lanes: the first row's place)
                for (auto lane = count; lane < Float8::SIZE; ++lane)
                {
                    lanes.set(lane, rows.front(), Zero<ASizeT>());
                    centers.soaX[lane] = centers.soaX[Zero<ASizeT>()];
                    centers.soaY[lane] = centers.soaY[Zero<ASizeT>()];
                    centers.soaZ[lane] = centers.soaZ[Zero<ASizeT>()];
                }
                add();
            }
            return light;
        }
    }

    FogScattering scatterInFog(
        const SceneShader& scene, const Raytrace& raytrace, const Float distance, const ASizeT maxSamples,
        const Float visibilityCutoff, FogCache& cache, StatisticsCookie& statistics
    ) noexcept
    {
        FogScattering result;
        const auto& fog = *scene.getFog();
        const auto& context = *raytrace.spectralContext;
        const auto& ray = raytrace.rayCast.ray;
        const FogWay way(fog, ray, distance);
        if (!way.isFoggy() || context.fog.albedos.empty())
        {
            return result;
        }
        result.transmittance = way.transmittance();
        result.depth = way.to();
        // (a branch: only a sky's air asks for it)
        if (scene.airShows(ray, way.to(), context))
        {
            result.middle = way.middle();
        }

        // light scattered more than once: as if the ambient light came from everywhere
        auto albedo = Zero<spectral::SpectralVector>();
        auto meanAlbedo = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
        {
            albedo += context.fog.albedos[index].data * spectral::SpectralVector(way.shareOf(index));
            meanAlbedo += context.fog.meanAlbedos[index] * way.shareOf(index);
        }
        result.expected = context.fog.ambientBrightness * meanAlbedo * (One<Float>() - way.smoothTransmittance());
        result.light = context.ambient * (albedo * spectral::SpectralVector(One<Float>() - result.transmittance));
        // A diffuse ray, one of many: the fog's light on the surface that it left. It takes one sample, and the more
        // rarely the less its fog could scatter
        auto scale = One<Float>();
        if (raytrace.diffuseBounce)
        {
            const auto share = DiffuseRaysShare * meanAlbedo * (One<Float>() - way.smoothTransmittance());
            if (!(x(sequencePoint2D(deriveSeed(raytrace.seed, WaySeed), Zero<ASizeT>())) < share))
            {
                return result;
            }
            scale = std::max(One<Float>() / share, One<Float>());
        }

        auto& rows = cache.rows;
        rows.clear();
        auto total = Zero<Float>();
        auto doubtful = Zero<Float>();
        const auto segments = way.segments();
        // (a diffuse ray's sample may be off: there are many)
        const auto dense = raytrace.diffuseBounce ? Zero<Float>() : way.denseness();
        const auto& sceneLights = context.fog.lights;
        // which lights a diffuse ray takes
        std::optional<LightPicks> picks;
        if (raytrace.diffuseBounce)
        {
            cache.brought.resize((sceneLights.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE);
            picks.emplace(
                sceneLights, ray, segments,
                x(sequencePoint2D(deriveSeed(raytrace.seed, PickSeed), Zero<ASizeT>())), cache.brought
            );
        }
        const auto least = GlowCutoff * visibilityCutoff * static_cast<Float>(Float8::SIZE);
        std::optional<ShownLights> shownLights;
        // Without samples a ray must take no longer than with one, the setting next to it: no shadow rays, no points of
        // the lights but the distant ones', and rows only for the lights with a beam or a front that may show. The
        // others take an estimate, 8 at a time (a diffuse ray picks its few as ever)
        const auto unsampled = maxSamples == Zero<ASizeT>();
        const auto estimates = unsampled && !picks;
        // their light per the fog's mean albedo
        auto estimated = Zero<spectral::SpectralVector>();
        if (estimates)
        {
            for (auto first = Zero<ASizeT>(); first < sceneLights.estimatedCount(); first += Float8::SIZE)
            {
                const auto brought = sceneLights.estimates(first, ray, fog, way, segments, context.fog.meanAlbedos);
                result.expected += horizontalSum(brought);
                estimated += sceneLights.spectrumOf(first, brought);
            }
        }
        const auto firstRow = estimates ? sceneLights.estimatedCount() : Zero<ASizeT>();
        if (!picks && sceneLights.size() - firstRow >= ManyLights)
        {
            shownLights.emplace(
                sceneLights, ray, way, segments, FaintLight * least / raytrace.importance,
                raytrace.fog
                    ? fraction(raytrace.fog->pickShift + GoldenFraction * static_cast<Float>(raytrace.stratum))
                    : x(sequencePoint2D(deriveSeed(raytrace.seed, PickSeed), Zero<ASizeT>()))
            );
        }
        // Without samples, a light without a beam brings what a guess says where it is far too faint to show
        const auto leastGuessed = least / raytrace.importance;
        auto guessed = Zero<Float8>();
        auto isFaint = Zero<Float8>() < Zero<Float8>();
        for (auto index = firstRow; index < sceneLights.size(); ++index)
        {
            const auto& light = sceneLights[index];
            if (estimates && !shownLights && index < sceneLights.guessedCount())
            {
                const auto lane = index % Float8::SIZE;
                if (lane == Zero<ASizeT>() || index == firstRow)
                {
                    const auto brings = sceneLights.brings(index - lane, ray, segments);
                    guessed = sceneLights.guesses(index - lane, ray, fog, way, brings);
                    isFaint = brings < Float8(leastGuessed);
                }
                if (((isNegative(isFaint) >> lane) & 1) != 0)
                {
                    result.expected += guessed[lane];
                    estimated += sceneLights.spectrumOf(light) * spectral::SpectralVector(guessed[lane]);
                    continue;
                }
            }
            auto picked = One<Float>();
            auto expectedShare = One<Float>();
            if (picks)
            {
                picked = picks->take(index);
            }
            else if (shownLights)
            {
                const auto pick = shownLights->take(index);
                picked = pick.row;
                expectedShare = pick.expectedShare;
                result.expected += pick.expected;
            }
            if (!(picked > Zero<Float>()))
            {
                continue;
            }
            const auto isSun = light.portals && !light.environment;
            // (without samples a light's way counts for its row as a whole: lightOfRows)
            const auto itsWay = unsampled && !light.distant ? Zero<Float>() : dense;
            auto& row = isSun
                ? rows.emplace_back(
                      light, fog, way,
                      PortalShafts(*light.portals, light.axis, light.spread, ray, way.from(), way.to()), ray,
                      context.fog.meanAlbedos, itsWay
                  )
                : rows.emplace_back(light, fog, way, segments, ray, context.fog.meanAlbedos, itsWay);
            result.expected += expectedShare * row.expected;
            if (picks || shownLights)
            {
                row.fade(picked);
            }
            if (row.sum > Zero<Float>())
            {
                total += row.sum;
                doubtful += row.doubtfulSum;
            }
            else
            {
                rows.pop_back();
            }
        }
        // The glowing objects that are no lights: a row for those whose halo may show in the pixel, coming in by and by
        // so that no edge shows
        const auto& glows = context.fog.glows;
        const auto density = FogLightLanes::densityOf(segments);
        for (auto first = Zero<ASizeT>(); first < glows.size(); first += Float8::SIZE)
        {
            // (most of them are too far away or too dim for any fog between: a test without their angles)
            const auto perLeast = Float8(raytrace.importance / least);
            if (allTrue(glows.bringsAtMost(first, ray, density) * perLeast < One<Float8>()))
            {
                continue;
            }
            const auto shows = glows.brings(first, ray, segments) * perLeast;
            auto lanes = isNegative(shows > One<Float8>());
            if (estimates && lanes != 0)
            {
                const auto brought = clamp(shows - One<Float8>(), Zero<Float8>(), One<Float8>())
                    * glows.estimates(first, ray, fog, way, segments, context.fog.meanAlbedos);
                result.expected += horizontalSum(brought);
                estimated += glows.spectrumOf(first, brought);
                // (the lanes from the first light on that takes a row)
                const auto done = std::min(std::max(glows.estimatedCount(), first) - first, Float8::SIZE);
                lanes = (lanes >> done) << done;
            }
            for (; lanes != 0; lanes &= lanes - 1)
            {
                const auto lane = static_cast<ASizeT>(std::countr_zero(static_cast<UInt_32>(lanes)));
                auto& row = rows.emplace_back(
                    glows[first + lane], fog, way, segments, ray, context.fog.meanAlbedos,
                    unsampled ? Zero<Float>() : dense
                );
                row.fade(std::min(shows[lane] - One<Float>(), One<Float>()));
                if (!(row.sum > Zero<Float>()))
                {
                    rows.pop_back();
                    continue;
                }
                result.expected += row.expected;
                total += row.sum;
            }
        }
        if (unsampled && meanAlbedo > Zero<Float>())
        {
            estimated += lightOfRows(scene, context, way, ray, rows);
            // (with the wisps as the ray's whole way through them has them)
            const auto smooth = One<Float>() - way.smoothTransmittance();
            const auto wisps = smooth > Zero<Float>() ? (One<Float>() - way.transmittance()) / smooth : One<Float>();
            result.light.data += estimated * albedo * spectral::SpectralVector(scale * wisps / meanAlbedo);
        }
        if (rows.empty())
        {
            return result;
        }

        std::array<const FogLight*, Float8::SIZE> lights;
        if (unsampled)
        {
            // The distant lights (the environment, suns), whose light has no spectrum of its own: each at the middle of
            // its brightest stratum. As many samples would take a shadow ray each
            const ScatteredLight scattered(scene, raytrace, One<ASizeT>(), cache, statistics);
            FogRow::Lanes lanes;
            auto weights = Zero<Float8>();
            auto count = Zero<ASizeT>();
            const auto add = [&]
            {
                const auto [distances, steps] = lanes.at(Half<Float8>());
                const ScatterPoints points(
                    fog, context.fog, way, ray, clamp(distances, Float8(way.from()), Float8(way.to()))
                );
                scattered.add(points, lights, steps * weights, Zero<ASizeT>(), count, false, result.light);
                count = Zero<ASizeT>();
            };
            for (const auto& row : rows)
            {
                if (!row.light->distant)
                {
                    continue;
                }
                const auto [stratum, weight] = row.brightestOf(Zero<ASizeT>(), row.strata);
                // (the lanes that no other light takes: the same place)
                for (auto lane = count; lane < Float8::SIZE; ++lane)
                {
                    lanes.set(lane, row, stratum);
                }
                lights[count] = row.light;
                weights[count] = scale * row.part * weight;
                if (++count == Float8::SIZE)
                {
                    add();
                }
            }
            if (count > Zero<ASizeT>())
            {
                add();
            }
            return result;
        }

        // (a branch: few scenes have portals. Where no light is likely, the doubtful one stays as it is)
        if (doubtful > Zero<Float>() && total > doubtful)
        {
            const auto most = DoubtfulShare * (total - doubtful);
            const auto limit = std::min(most / doubtful, One<Float>());
            total = Zero<Float>();
            for (auto& row : rows)
            {
                row.limitDoubtful(row.doubtfulSum * limit);
                total += row.sum;
            }
        }

        const auto shift = fraction(
            (raytrace.fog ? raytrace.fog->shift
                          : x(sequencePoint2D(deriveSeed(raytrace.strataSeed, WaySeed), Zero<ASizeT>())))
            + GoldenFraction * static_cast<Float>(raytrace.stratum)
        );
        // A ray whose fog doesn't show takes its samples as rarely as it would show, and as much more of their light.
        // (From half the cutoff on: the rows' light is about what comes, in a dark haze its noise shows sooner than a
        // surface's.)
        const auto shown = total / static_cast<Float>(Float8::SIZE) * raytrace.importance;
        const auto cutoff = Half<Float>() * visibilityCutoff;
        if (shown < cutoff)
        {
            const auto share = shown / cutoff;
            if (!(y(sequencePoint2D(deriveSeed(raytrace.seed, WaySeed), Zero<ASizeT>())) < share))
            {
                return result;
            }
            scale /= share;
        }

        const auto samples = SceneShader::areaLightSamples(
            raytrace.diffuseBounce ? One<ASizeT>() : maxSamples, raytrace.visibilityIndex
        );
        const auto perSample = total / static_cast<Float>(samples);
        const ScatteredLight scattered(scene, raytrace, samples, cache, statistics);
        // the samples at even distances over the rows' weights side by side: one walk over them
        auto row = Zero<ASizeT>();
        auto before = Zero<Float>();
        for (auto first = Zero<ASizeT>(); first < samples; first += Float8::SIZE)
        {
            const auto count = std::min(samples - first, Float8::SIZE);
            FogRow::Lanes lanes;
            Float8 variables;
            Float8 weights;
            for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
            {
                const auto target = (static_cast<Float>(first + lane) + shift) * perSample;
                while (row + One<ASizeT>() < rows.size() && target - before >= rows[row].sum)
                {
                    before += rows[row].sum;
                    ++row;
                }
                const auto& strata = rows[row].weights;
                auto left = target - before;
                auto stratum = Zero<ASizeT>();
                while (stratum + One<ASizeT>() < rows[row].strata && left >= strata[stratum])
                {
                    left -= strata[stratum];
                    ++stratum;
                }
                variables[lane] = clamp(left / strata[stratum], Zero<Float>(), BelowOne);
                weights[lane] = scale * rows[row].part * perSample / strata[stratum];
                lights[lane] = rows[row].light;
                lanes.set(lane, rows[row], stratum);
            }
            auto [distances, steps] = lanes.at(variables);
            distances = clamp(distances, Float8(way.from()), Float8(way.to()));
            const ScatterPoints points(fog, context.fog, way, ray, distances);
            scattered.add(points, lights, steps * weights, first, count, true, result.light);
        }
        return result;
    }
}
