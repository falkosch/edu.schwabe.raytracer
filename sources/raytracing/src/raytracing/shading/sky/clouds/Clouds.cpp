#include "raytracing/shading/sky/clouds/Clouds.h"
#include "../../../../stdafx.h"

#include "raytracing/common/float_array.h"

#include <shading/henyey_greenstein.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace raytracer::sky
{
    namespace
    {
        // Droplets and ice crystals send light on, by a narrow lobe, and a little of it back
        constexpr auto Forward = static_cast<Float>(0.86);
        constexpr auto Backward = static_cast<Float>(-0.25);
        constexpr auto BackwardShare = static_cast<Float>(0.08);
        // The mean cosine of a turn, the share of the turns that hardly are any (its square), and what they leave
        constexpr auto MeanCosine = (1.0 - 0.08) * 0.86 - 0.08 * 0.25;
        constexpr auto Unturned = static_cast<Float>(1.0 - MeanCosine * MeanCosine);
        constexpr auto Reduced = static_cast<Float>(1.0 - MeanCosine);

        // The steps of the depths around a place, in the layer's clouds: towards a light, away from it, up and down
        struct Way
        {
            Float first;
            Float growth;
            ASizeT steps;
        };

        constexpr Way TowardsLight{static_cast<Float>(0.012), static_cast<Float>(1.55), 10};
        constexpr Way AwayFromLight{static_cast<Float>(0.015), static_cast<Float>(1.8), 7};
        constexpr Way UpAndDown{static_cast<Float>(0.015), static_cast<Float>(1.8), 7};
        // The same through what falls from the clouds, which has no fine shapes
        constexpr Way ThroughFalling{static_cast<Float>(0.05), static_cast<Float>(2.2), 5};

        // A ray's steps: through clear air in the layer's clouds, within clouds in the distances over which light falls
        // to 1/e there, half of one for a ray as wide as a pixel and all of it for the wide ones of a map, and
        // everywhere at least so long as seen from the ground
        constexpr auto CoarseStep = static_cast<Float>(0.025);
        constexpr auto FineStep = static_cast<Float>(0.5);
        constexpr auto LeastAngle = static_cast<Float>(0.0025);
        // The steps below the clouds, through what falls from them, and how long they are at least as seen from there
        constexpr auto FallingStep = static_cast<Float>(0.07);
        constexpr auto FallingAngle = static_cast<Float>(0.01);

        // How much longer a ray's fine steps are by how wide it is
        [[nodiscard]] Float stretchOf(const Float spread) noexcept
        {
            return clamp(spread * static_cast<Float>(200), One<Float>(), Two<Float>());
        }

        // A ray ends where less light than this would come through
        constexpr auto LeastTransmittance = static_cast<Float>(0.004);

        [[nodiscard]] Float8 laneNumbers() noexcept
        {
            alignas(YMM_ALIGNMENT) static constexpr auto Lanes = floatArray({0, 1, 2, 3, 4, 5, 6, 7});
            return Float8(Lanes.data());
        }

        // Each lane the one before it, the first 0
        [[nodiscard]] Float8 shifted(const Float8& values) noexcept
        {
            const auto lower = lowerHalf(values);
            const auto upper = upperHalf(values);
            const auto oneOn = [](const Float4& half)
            {
                return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Y, VectorIndices::Z>(half);
            };
            return Float8(
                blend<true, false, false, false>(oneOn(lower), Zero<Float4>()),
                blend<true, false, false, false>(oneOn(upper), wwww(lower))
            );
        }

        // Each lane the one after it, the last 0
        [[nodiscard]] Float8 shiftedBack(const Float8& values) noexcept
        {
            const auto upper = upperHalf(values);
            const auto oneBack = [](const Float4& half)
            {
                return swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(half);
            };
            return Float8(
                blend<false, false, false, true>(oneBack(lowerHalf(values)), xxxx(upper)),
                blend<false, false, false, true>(oneBack(upper), Zero<Float4>())
            );
        }

        // Each lane the sum of those up to it
        [[nodiscard]] Float8 summed(const Float8& values) noexcept
        {
            const auto ones = values + shifted(values);
            const auto lower = lowerHalf(ones);
            const auto upper = upperHalf(ones);
            // (pairs, then fours)
            const auto twoOn = [](const Float4& half)
            {
                return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::Y>(half);
            };
            const auto lowerSums = lower + blend<true, true, false, false>(twoOn(lower), Zero<Float4>());
            const auto upperPairs = upper + blend<true, true, false, false>(
                twoOn(upper), swizzle<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(lower)
            );
            return Float8(lowerSums, upperPairs + lowerSums);
        }

        // The light that has lost its direction at a place, as radiance per a light's irradiance across its rays, by
        // how deep the place lies straight below the surface that the light meets and how deep the cloud goes on from
        // there (depths for turns of all angles alike), and by the cosine of the light at that surface: the two-stream
        // solution of a slab, which grows below the surface first, its numbers fitted to slabs traced photon by photon
        // with these phase functions (optical depths from 0.3 to 100, cosines from 0.12 to 1: as a rule within a
        // third, up to a half off straight towards a light above). A thin slab scatters once at most, which the phase
        // functions have
        [[nodiscard]] Float8 diffused(const Float8& before, const Float8& behind, const Float8& cosines) noexcept
        {
            const auto depth = before + behind;
            const auto arriving = cosines * multiplyAdd(
                cosines, Float8(static_cast<Float>(0.6556)), Float8(static_cast<Float>(0.1831))
            );
            const auto left = (behind + Float8(static_cast<Float>(0.542)))
                / (depth + Float8(static_cast<Float>(1.741)));
            const auto grown = One<Float8>()
                - Float8(static_cast<Float>(0.835)) * exp(before * Float8(static_cast<Float>(-1.419)));
            return arriving * left * grown * (One<Float8>() - exp(depth * Float8(static_cast<Float>(-2.313))));
        }

        // The radiance at a place between two half spaces of even light, per that of the first
        [[nodiscard]] Float8 shareOfFirst(const Float8& towards, const Float8& away) noexcept
        {
            constexpr auto Edge = static_cast<Float>(2.0 / 3.0);
            return (away + Float8(Edge)) / (towards + away + Float8(Two<Float>() * Edge));
        }

        // The optical depths between 8 points of a march and the ones before them; the first has none
        [[nodiscard]] Float8 depthsBetween(const Float8& densities, const Float step) noexcept
        {
            return select(
                laneNumbers() > Half<Float8>(), (densities + shifted(densities)) * Float8(Half<Float>() * step),
                Zero<Float8>()
            );
        }

        // How a ray meets a thin layer: straight through at 8 points along what it covers of it, how far away, and by
        // which sine
        struct Meeting
        {
            Float8 depths;
            Float distance;
            Float sine;
        };

        [[nodiscard]] Meeting meetingOf(
            const CloudLayer& layer, const AirPath& path, const Float distance, const Float spread
        ) noexcept
        {
            // (along the level the way through it would have no end)
            constexpr auto Least = static_cast<Float>(0.01);
            const auto there = max(vectorization::abs(path.sineAt(distance)), Least);
            const auto width = distance * spread;
            const auto length = width / there;
            const auto along = Float8(distance)
                + (laneNumbers() - Float8(static_cast<Float>(3.5))) * Float8(length * static_cast<Float>(0.125));
            const auto depths = layer.depth(path.placesAt(along), max(width, length * static_cast<Float>(0.125)));
            return {depths, distance, there};
        }

        // What a light's direction does: the phase functions of light turned once and of light turned a few times
        struct Phases
        {
            Float once;
            Float often;
        };

        [[nodiscard]] Phases phasesAt(const Float cosine) noexcept
        {
            const auto values = shading::henyeyGreenstein(
                Float8(cosine),
                Float8(
                    Float4(Forward, Backward, static_cast<Float>(MeanCosine * MeanCosine), Zero<Float>()),
                    Zero<Float4>()
                )
            );
            // (the fit's factor of what is turned more than once)
            return {
                values[0] + (values[1] - values[0]) * BackwardShare, values[2] * static_cast<Float>(1.38)
            };
        }
    }

    Clouds::Clouds(std::vector<std::shared_ptr<const CloudLayer>> layersIn, CloudSurroundings surroundingsIn)
        : layers(std::move(layersIn)), surroundings(std::move(surroundingsIn))
    {
        std::erase_if(layers, [](const std::shared_ptr<const CloudLayer>& layer) { return layer->empty(); });
        std::ranges::stable_sort(layers, {}, [](const std::shared_ptr<const CloudLayer>& layer)
        {
            return layer->getParameters().height;
        });
        surroundings.lights.resize(std::min(surroundings.lights.size(), MaxLights));
    }

    bool Clouds::empty() const noexcept
    {
        return layers.empty();
    }

    const std::vector<std::shared_ptr<const CloudLayer>>& Clouds::getLayers() const noexcept
    {
        return layers;
    }

    const CloudSurroundings& Clouds::getSurroundings() const noexcept
    {
        return surroundings;
    }

    HosekWilkieSky::BandBlocks
    Clouds::lightAt(const CloudLight& light, const Float height, const Float sine) const noexcept
    {
        // the share of its disc above the planet's edge
        const auto edge = -vectorization::sqrt(Two<Float>() * height / PlanetRadius);
        const auto shown = clamp(
            Half<Float>() + Half<Float>() * (sine - edge) / max(light.sine, static_cast<Float>(1e-4)), Zero<Float>(),
            One<Float>()
        );
        if (!(shown > Zero<Float>()))
        {
            return {Zero<Float8>(), Zero<Float8>()};
        }
        const auto through = [&](const ASizeT block)
        {
            return light.light[block] * exp(-surroundings.air[block].fromOutside(height, sine)) * Float8(shown);
        };
        return {through(0), through(1)};
    }

    Float Clouds::lowest() const noexcept
    {
        auto lowest = AirPath::Never;
        for (const auto& layer : layers)
        {
            lowest = min(lowest, layer->bottom());
        }
        return lowest;
    }

    Float Clouds::lowestBase() const noexcept
    {
        auto lowest = AirPath::Never;
        for (const auto& layer : layers)
        {
            lowest = min(lowest, layer->base());
        }
        return lowest;
    }

    Float Clouds::shareAbove(const Float height) const noexcept
    {
        auto above = Zero<Float>();
        auto all = Zero<Float>();
        for (const auto& layer : layers)
        {
            const auto& parameters = layer->getParameters();
            const auto hides = One<Float>() - layer->meanTransmittance();
            // (a thin layer is a sheet: above or not)
            const auto left = isThin(parameters.kind)
                                  ? (height > layer->base() ? Zero<Float>() : One<Float>())
                                  : (parameters.height + parameters.thickness - height) / parameters.thickness;
            above += hides * clamp(left, Zero<Float>(), One<Float>());
            all += hides;
        }
        return all > Zero<Float>() ? above / all : Zero<Float>();
    }

    template <typename Visit>
    void Clouds::stepThrough(
        const CloudLayer& layer, const AirPath& path, const Passage& passage, const Float spread, Visit&& visit
    ) noexcept
    {
        constexpr auto Intervals = static_cast<Float>(7);
        constexpr auto Seventh = static_cast<Float>(1.0 / 7.0);
        const auto& parameters = layer.getParameters();
        const auto size = parameters.size;
        const auto to = passage.to;
        auto start = passage.from;
        auto goesOn = true;
        // the next 8 points, by steps that end where the way does: at a surface within a cloud, too
        const auto falling = passage.part == Part::Falling;
        const auto visitNext = [&](const Float longest)
        {
            const auto ends = !(start + longest * Intervals < to);
            const auto step = ends ? (to - start) * Seventh : longest;
            const auto along = multiplyAdd(laneNumbers(), Float8(step), Float8(start));
            const auto places = path.placesAt(along);
            start = ends ? to : start + step * Intervals;
            // (what is finer than half of the long steps through what falls fades)
            const auto densities = falling
                                       ? layer.fallingAt(places, max(spread * start, Half<Float>() * longest))
                                       : layer.extinction(places, spread * start, true);
            if (anyTrue(densities > Zero<Float8>()))
            {
                goesOn = visit(places, along, densities, step);
            }
        };
        if (falling)
        {
            while (start < to && goesOn)
            {
                visitNext(max(size * FallingStep, start * FallingAngle));
            }
            return;
        }
        // short steps within a cloud's reach, by how far light gets in it
        const auto stretch = stretchOf(spread);
        const auto finest = min(size * CoarseStep, FineStep * stretch * parameters.distance);
        auto fine = Zero<Float>();
        while (start < to && goesOn)
        {
            const auto coarse = max(size * CoarseStep, start * LeastAngle);
            if (!(start < fine))
            {
                const auto ahead = path.placesAt(multiplyAdd(laneNumbers(), Float8(coarse), Float8(start)));
                const auto next = start + coarse * Intervals;
                if (!layer.mayHold(ahead, spread * next))
                {
                    start = next;
                    continue;
                }
                fine = next;
            }
            visitNext(max(finest, start * LeastAngle * stretch));
        }
    }

    template <typename Visit>
    void Clouds::overLayers(const AirPath& path, Visit&& visit) const noexcept
    {
        const auto start = path.startHeight();
        const auto end = path.length();
        const auto falls = y(path.direction()) < Zero<Float>();
        auto goesOn = true;
        const auto throughSheet = [&](const ASizeT index, const Float at, const bool downwards)
        {
            if (goesOn && at < end)
            {
                goesOn = visit(index, Passage{at, at, downwards, Part::Sheet});
            }
        };
        // down through what lies between two heights, or up through it, by a way that comes from above or below it
        const auto fallsThrough = [&](const ASizeT index, const Float base, const Float top, const Part part)
        {
            if (!goesOn || !(start > base) || !(base < top))
            {
                return;
            }
            const auto from = start > top ? path.fallsTo(top) : Zero<Float>();
            // (one that doesn't reach its base leaves it at the top)
            const auto through = path.fallsTo(base);
            const auto to = min(through < AirPath::Never ? through : path.risesTo(top), end);
            if (from < to)
            {
                goesOn = visit(index, Passage{from, to, true, part});
            }
        };
        const auto risesThrough = [&](const ASizeT index, const Float base, const Float top, const Part part)
        {
            const auto inside = !falls && !(start < base);
            if (!goesOn || !(base < top) || (inside && !(start < top))
                || (falls && start > base && !(path.fallsTo(base) < AirPath::Never)))
            {
                return;
            }
            const auto from = inside ? Zero<Float>() : path.risesTo(base);
            const auto to = min(path.risesTo(top), end);
            if (from < to)
            {
                goesOn = visit(index, Passage{from, to, false, part});
            }
        };
        for (auto above = falls ? layers.size() : Zero<ASizeT>(); above > Zero<ASizeT>() && goesOn; --above)
        {
            const auto index = above - One<ASizeT>();
            const auto& layer = *layers[index];
            const auto& parameters = layer.getParameters();
            if (isThin(parameters.kind))
            {
                throughSheet(index, path.fallsTo(layer.base()), true);
            }
            else
            {
                fallsThrough(index, layer.base(), parameters.height + parameters.thickness, Part::Clouds);
            }
            fallsThrough(index, layer.bottom(), layer.base(), Part::Falling);
        }
        for (auto index = Zero<ASizeT>(); index < layers.size() && goesOn; ++index)
        {
            const auto& layer = *layers[index];
            const auto& parameters = layer.getParameters();
            risesThrough(index, layer.bottom(), layer.base(), Part::Falling);
            if (isThin(parameters.kind))
            {
                throughSheet(index, path.risesTo(layer.base()), false);
            }
            else
            {
                risesThrough(index, layer.base(), parameters.height + parameters.thickness, Part::Clouds);
            }
        }
    }

    void Clouds::march(
        const CloudLayer& layer, const AirPath& path, const Passage& passage, const Float spread, Scattered& scattered
    ) const noexcept
    {
        const auto& parameters = layer.getParameters();
        const auto size = parameters.size;
        const auto perThickness = Float8(One<Float>() / parameters.thickness);

        // (a light's phase functions, the way to it)
        std::array<Phases, MaxLights> phases;
        const auto lightCount = surroundings.lights.size();
        for (auto index = Zero<ASizeT>(); index < lightCount; ++index)
        {
            phases[index] = phasesAt(dot3(path.direction(), surroundings.lights[index].direction));
        }
        const auto falling = passage.part == Part::Falling;
        // the depth along a way from the places, within what falls alone or through all of it and the clouds
        const auto depthAlong = [&](const Float3x8& places, const Float4& way, const Way& steps, const bool rainAlone)
        {
            auto step = steps.first * size;
            auto at = Zero<Float>();
            auto depth = Zero<Float8>();
            for (auto index = Zero<ASizeT>(); index < steps.steps; ++index)
            {
                const auto middle = Float8(at + Half<Float>() * step);
                const auto there = Float3x8(
                    places.soaX + middle * Float8(x(way)), places.soaY + middle * Float8(y(way)),
                    places.soaZ + middle * Float8(z(way))
                );
                const auto width = Half<Float>() * step;
                const auto densities =
                    rainAlone ? layer.fallingAt(there, width) : layer.extinction(there, width, !falling);
                depth = multiplyAdd(densities, Float8(step), depth);
                at += step;
                step *= steps.growth;
            }
            return depth;
        };

        // the same from places in what falls: up to the base, by its density at both ends and between them, and the
        // clouds from there on (by steps from the places the base was in one or the other, and the light had terraces)
        const auto depthFrom = [&](const Float3x8& places, const Float4& way, const Way& steps)
        {
            constexpr auto Least = static_cast<Float>(0.02);
            if (!falling)
            {
                return depthAlong(places, way, steps, false);
            }
            if (!(y(way) > Least))
            {
                return depthAlong(places, way, ThroughFalling, true);
            }
            const auto toBase = max(Float8(layer.base()) - places.soaY, Zero<Float8>()) * Float8(One<Float>() / y(way));
            const auto at = [&](const Float8& distances)
            {
                return Float3x8(
                    places.soaX + distances * Float8(x(way)), places.soaY + distances * Float8(y(way)),
                    places.soaZ + distances * Float8(z(way))
                );
            };
            const auto width = static_cast<Float>(0.05) * size;
            const auto atBase = at(toBase);
            const auto densities = layer.fallingAt(places, width) + layer.fallingAt(atBase, width)
                + Float8(static_cast<Float>(4)) * layer.fallingAt(at(toBase * Half<Float8>()), width);
            return densities * toBase * Float8(static_cast<Float>(1.0 / 6.0)) + depthAlong(atBase, way, steps, false);
        };

        auto transmittance = One<Float>();
        auto distances = Zero<Float>();
        auto all = Zero<Float>();
        stepThrough(layer, path, passage, spread, [&](
            const Float3x8& places, const Float8& along, const Float8& densities, const Float step
        )
        {
            const auto depths = depthsBetween(densities, step);
            const auto upTo = summed(depths);
            const auto arriving = Float8(transmittance) * exp(depths - upTo);
            const auto taken = arriving * (One<Float8>() - exp(-depths));
            transmittance *= std::exp(-upTo[7]);

            // the light at the points, between them that of their mean by how much each scatters
            const auto before = shifted(densities);
            const auto ofPoint = select(
                densities + before > Zero<Float8>(), densities / (densities + before), Zero<Float8>()
            ) * taken;
            const auto ofBefore = taken - ofPoint;
            const auto weights = ofPoint + shiftedBack(ofBefore);
            const auto heights = clamp(
                (places.soaY - Float8(parameters.height)) * perThickness, Zero<Float8>(), One<Float8>()
            );
            distances += horizontalSum(weights * along);
            all += horizontalSum(weights);

            const auto reduced = Float8(Reduced);
            const auto above = depthFrom(places, OneY<Float4>(), UpAndDown) * reduced;
            const auto below = depthFrom(places, -OneY<Float4>(), UpAndDown) * reduced;
            for (auto index = Zero<ASizeT>(); index < lightCount; ++index)
            {
                const auto& way = surroundings.lights[index].direction;
                const auto towards = depthFrom(places, way, TowardsLight);
                const auto away = depthFrom(places, -way, AwayFromLight);
                const auto straight = exp(-towards);
                const auto hardlyTurned = exp(-towards * Float8(Unturned)) - straight;
                // the light's cosine at the cloud's surface: how much deeper the place lies along the light than along
                // the shortest way out on that side
                const auto depth = towards * reduced;
                const auto shortest = min(y(way) < Zero<Float>() ? below : above, depth);
                const auto near = Float8(static_cast<Float>(0.1));
                const auto cosines = (shortest + near) / (depth + near);
                const auto light = straight * Float8(phases[index].once)
                    + hardlyTurned * Float8(phases[index].often)
                    + diffused(depth * cosines, away * reduced * cosines, cosines);
                const auto sent = light * weights;
                const auto atTop = horizontalSum(sent * heights);
                scattered.atTop[index] += atTop;
                scattered.atBase[index] += horizontalSum(sent) - atTop;
            }
            const auto fromAbove = horizontalSum(shareOfFirst(above, below) * weights);
            scattered.fromAbove += fromAbove;
            scattered.fromBelow += horizontalSum(weights) - fromAbove;
            return transmittance > LeastTransmittance;
        });
        scattered.transmittance = transmittance > LeastTransmittance ? transmittance : Zero<Float>();
        scattered.distance = all > Zero<Float>() ? distances / all : passage.from;
    }

    void Clouds::meet(
        const CloudLayer& layer, const AirPath& path, const Passage& passage, const Float spread, Scattered& scattered
    ) const noexcept
    {
        const auto [depths, distance, there] = meetingOf(layer, path, passage.from, spread);
        scattered.distance = distance;
        if (!anyTrue(depths > Zero<Float8>()))
        {
            return;
        }
        constexpr auto Eighth = static_cast<Float>(0.125);
        const auto seen = depths * Float8(One<Float>() / there);
        const auto passed = exp(-seen);
        const auto taken = One<Float8>() - passed;
        scattered.transmittance = horizontalSum(passed) * Eighth;

        // how deep the light that comes out starts on average, from the side that the ray comes from
        const auto small = seen < Float8(static_cast<Float>(0.02));
        const auto deep = select(
            small, Half<Float8>(), One<Float8>() / max(seen, Float8(static_cast<Float>(0.02)))
                - passed / max(taken, Float8(static_cast<Float>(0.01)))
        ) * depths * Float8(Reduced);
        const auto rest = max(depths * Float8(Reduced) - deep, Zero<Float8>());
        for (auto index = Zero<ASizeT>(); index < surroundings.lights.size(); ++index)
        {
            const auto& light = surroundings.lights[index];
            const auto [once, often] = phasesAt(dot3(path.direction(), light.direction));
            // the light's height above the level there; clouds have sides, so along the level it doesn't pass all
            // (seen from the ray's side: below 0 it lights the side that the ray comes from)
            const auto above = dot3(path.upAt(distance), light.direction);
            const auto height = passage.downwards ? -above : above;
            const auto slant = Float8(One<Float>() / max(vectorization::abs(height), static_cast<Float>(0.12)));
            // light that a slab lets through or sends back, by how fast it falls along its way in
            const auto sentOf = [&](const Float8& arriving)
            {
                if (height > Zero<Float>())
                {
                    const auto apart = seen - arriving;
                    const auto near = abs(apart) < Float8(static_cast<Float>(1e-3));
                    return seen * select(
                        near, exp(-arriving),
                        (exp(-arriving) - passed) / select(near, One<Float8>(), apart)
                    );
                }
                const auto both = seen + arriving;
                return select(
                    both > Zero<Float8>(),
                    seen * (One<Float8>() - exp(-both)) / max(both, Float8(static_cast<Float>(1e-6))), Zero<Float8>()
                );
            };
            const auto arriving = depths * slant;
            const auto straight = sentOf(arriving);
            const auto hardlyTurned = sentOf(arriving * Float8(Unturned)) - straight;
            const auto cosine = Float8(min(vectorization::abs(height), One<Float>()));
            const auto spreadOut =
                height > Zero<Float>() ? diffused(rest, deep, cosine) : diffused(deep, rest, cosine);
            const auto sent = Eighth * horizontalSum(
                straight * Float8(once) + hardlyTurned * Float8(often) + spreadOut * taken
            );
            scattered.atBase[index] = Half<Float>() * sent;
            scattered.atTop[index] = Half<Float>() * sent;
        }
        const auto upwards = passage.downwards ? deep : rest;
        const auto downwards = passage.downwards ? rest : deep;
        scattered.fromAbove = Eighth * horizontalSum(shareOfFirst(upwards, downwards) * taken);
        scattered.fromBelow = Eighth * horizontalSum(taken) - scattered.fromAbove;
    }

    CloudView Clouds::view(const AirPath& path, const Float spread) const noexcept
    {
        CloudView result;
        result.ofSky = {Zero<Float8>(), Zero<Float8>()};
        // the share of the clear sky's light that comes from the air before a depth of it
        std::array<Float8, 2> whole;
        for (auto block = Zero<ASizeT>(); block < whole.size(); ++block)
        {
            const auto all =
                surroundings.air[block].fromOutside(Zero<Float>(), max(y(path.direction()), Zero<Float>()));
            whole[block] = One<Float8>() / (One<Float8>() - exp(-all));
        }
        auto passed = One<Float>();
        overLayers(path, [&](const ASizeT index, const Passage& passage)
        {
            const auto& layer = *layers[index];
            const auto& parameters = layer.getParameters();
            Scattered scattered;
            if (passage.part == Part::Sheet)
            {
                meet(layer, path, passage, spread, scattered);
            }
            else
            {
                march(layer, path, passage, spread, scattered);
            }
            if (!(scattered.transmittance < One<Float>()))
            {
                return true;
            }
            // (the light that the layers above leave one)
            auto fromHigher = One<Float>();
            for (auto higher = index + One<ASizeT>(); higher < layers.size(); ++higher)
            {
                fromHigher *= layers[higher]->meanTransmittance();
            }

            const auto top = parameters.height + parameters.thickness;
            const auto height = max(path.heightAt(scattered.distance), Zero<Float>());
            const auto up = path.upAt(scattered.distance);
            HosekWilkieSky::BandBlocks light{Zero<Float8>(), Zero<Float8>()};
            for (auto number = Zero<ASizeT>(); number < surroundings.lights.size(); ++number)
            {
                const auto& itself = surroundings.lights[number];
                const auto there = dot3(up, itself.direction);
                const auto atBase = lightAt(itself, parameters.height, there);
                const auto atTop = lightAt(itself, top, there);
                for (auto block = Zero<ASizeT>(); block < light.size(); ++block)
                {
                    light[block] += (atBase[block] * Float8(scattered.atBase[number])
                        + atTop[block] * Float8(scattered.atTop[number])) * Float8(fromHigher);
                }
            }
            // the air above the clouds is only a part of the sky's; the rest shines from below
            const auto aboveShare = std::exp(-height / AirDepth::MoleculesHeight);
            const auto airBelow = (One<Float>() - aboveShare);
            const auto taken = passed * (One<Float>() - scattered.transmittance);
            for (auto block = Zero<ASizeT>(); block < light.size(); ++block)
            {
                const auto fromAbove = surroundings.sky[block] * Float8(aboveShare);
                const auto fromBelow = surroundings.sky[block] * Float8(airBelow)
                    + surroundings.ground[block] * Float8(aboveShare);
                light[block] += fromAbove * Float8(scattered.fromAbove) + fromBelow * Float8(scattered.fromBelow);

                const auto air = exp(-surroundings.air[block].along(path, scattered.distance));
                const auto share = min((One<Float8>() - air) * whole[block], One<Float8>());
                result.light[block] += light[block] * air * Float8(passed);
                result.ofSky[block] += share * Float8(taken);
            }
            passed *= scattered.transmittance;
            return passed > LeastTransmittance;
        });
        for (auto block = Zero<ASizeT>(); block < whole.size(); ++block)
        {
            const auto& air = surroundings.air[block];
            const auto depth = path.length() < AirPath::Never
                                   ? air.along(path, path.length())
                                   : air.fromOutside(path.startHeight(), y(path.direction()));
            result.ofSky[block] += min((One<Float8>() - exp(-depth)) * whole[block], One<Float8>()) * Float8(passed);
        }
        result.transmittance = passed;
        return result;
    }

    CloudCover Clouds::cover(const AirPath& path, const Float spread) const noexcept
    {
        return coverOf(path, spread, Half<Float8>());
    }

    Float Clouds::passesAlong(const AirPath& path) const noexcept
    {
        return One<Float>() - coverOf(path, Zero<Float>(), One<Float8>()).share;
    }

    CloudCover Clouds::coverOf(const AirPath& path, const Float spread, const Float8& taking) const noexcept
    {
        auto passed = One<Float>();
        auto heights = Zero<Float>();
        overLayers(path, [&](const ASizeT index, const Passage& passage)
        {
            const auto& layer = *layers[index];
            const auto& parameters = layer.getParameters();
            if (passage.part == Part::Sheet)
            {
                const auto [depths, distance, there] = meetingOf(layer, path, passage.from, spread);
                const auto left = horizontalSum(exp(-depths * taking * Float8(One<Float>() / there)))
                    * static_cast<Float>(0.125);
                heights += passed * (One<Float>() - left)
                    * (parameters.height + Half<Float>() * parameters.thickness);
                passed *= left;
                return passed > LeastTransmittance;
            }
            stepThrough(layer, path, passage, spread, [&](
                const Float3x8& places, const Float8&, const Float8& densities, const Float step
            )
            {
                const auto depths = depthsBetween(densities, step) * taking;
                const auto upTo = summed(depths);
                const auto taken = Float8(passed) * exp(depths - upTo) * (One<Float8>() - exp(-depths));
                heights += horizontalSum(taken * places.soaY);
                passed *= std::exp(-upTo[7]);
                return passed > LeastTransmittance;
            });
            return passed > LeastTransmittance;
        });
        CloudCover result;
        result.share = One<Float>() - passed;
        result.height = result.share > Zero<Float>() ? heights / result.share : Zero<Float>();
        return result;
    }

    Float Clouds::meanPassed(const Float4& direction) const noexcept
    {
        // places over many of the largest clouds, spread by the golden ratio
        constexpr ASizeT Blocks = 16;
        constexpr auto Reach = static_cast<Float>(100);
        constexpr auto StepX = static_cast<Float>(0.7548776662466927);
        constexpr auto StepZ = static_cast<Float>(0.5698402909980532);
        auto largest = Zero<Float>();
        for (const auto& layer : layers)
        {
            largest = max(largest, layer->getParameters().size);
        }
        auto sum = Zero<Float8>();
        for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
        {
            const auto numbers = Float8(static_cast<Float>(block * Float8::SIZE)) + laneNumbers();
            const auto alongX = numbers * Float8(StepX);
            const auto alongZ = numbers * Float8(StepZ);
            sum += passes(
                Float3x8(
                    (alongX - floor(alongX)) * Float8(Reach * largest), Zero<Float8>(),
                    (alongZ - floor(alongZ)) * Float8(Reach * largest)
                ),
                direction
            );
        }
        return horizontalSum(sum) / static_cast<Float>(Blocks * Float8::SIZE);
    }

    Float8 Clouds::passes(const Float3x8& places, const Float4& direction) const noexcept
    {
        auto depth = Zero<Float8>();
        for (const auto& layer : layers)
        {
            depth += layer->depthTowards(places, direction);
        }
        return exp(-depth);
    }

    Float Clouds::meanTransmittance() const noexcept
    {
        auto passed = One<Float>();
        for (const auto& layer : layers)
        {
            passed *= layer->meanTransmittance();
        }
        return passed;
    }
}
