#include "raytracing/shading/fog/FogWay.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        // A fog that thins out with the height ends for the samples where all but this share of its depth lies before,
        // along rays that go on for more than so many of its falloff heights
        constexpr auto ThinnedOut = static_cast<Float>(1e-3);
        constexpr auto ThinningHeights = static_cast<Float>(8);

        // What stands for an endless depth: a fog that grows denser below the ground without an end, along a ray that
        // finds none (the shares of an infinite one are no numbers)
        constexpr auto Endless = static_cast<Float>(1e6);

        // Fog is dense from the second of these optical depths on, and thin up to the first
        constexpr auto ThinFog = static_cast<Float>(0.25);
        constexpr auto DenseFog = static_cast<Float>(1);
    }

    // (unevenShares, unevenDepths, edgeShares and formSpans stay as they are: only the volumes in unevenVolumes,
    // wispyEdges and crossedForms read theirs)
    FogWay::FogWay(const Fog& fogIn, const Ray& rayIn, const Float reach) noexcept
        : fog(&fogIn), ray(rayIn), begin(), end(), passing(One<Float>()), smoothPassing(One<Float>()),
          unevenVolumes(), wispyVolumes(), wispyEdges(), crossedForms()
    {
        const auto& lanes = fogIn.volumeLanes();
        const auto originHeights = Float8(y(ray.origin));
        const auto directionHeights = Float8(y(ray.direction));
        stretches = lanes.cross(
            Float3x8(convert<Float3>(ray.origin)), Float3x8(convert<Float3>(ray.direction)), Float8(reach)
        );
        auto depths = min(lanes.opticalDepths(originHeights, directionHeights, stretches), Float8(Endless));
        for (auto index = Zero<ASizeT>(); index < fogIn.count(); ++index)
        {
            // a form's parts within its box
            if (!fogIn.hasForm(index) || !(depths[index] > Zero<Float>()))
            {
                continue;
            }
            auto& spans = formSpans[index];
            fogIn.crossForm(index, ray, stretches.to[index], spans);
            depths[index] = spans.opticalDepth;
            if (spans.count > Zero<ASizeT>())
            {
                crossedForms |= One<UInt_32>() << index;
                stretches.from[index] = spans.begin();
                stretches.to[index] = spans.end();
            }
            else
            {
                stretches.to[index] = stretches.from[index];
            }
        }
        const auto crossed = depths > Zero<Float8>();
        if (!anyTrue(crossed))
        {
            return;
        }
        begin = min(select(crossed, stretches.from, Float8(std::numeric_limits<Float>::max())));
        reaches = stretches.to;
        // where the first volume lets nothing pass any more
        auto deepEnd = std::numeric_limits<Float>::max();
        // what the wisps add to the depth
        auto wispsDepth = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < fogIn.count(); ++index)
        {
            // (branches: few rays go so deep, few fogs thin out along the ray, and few volumes are uneven)
            const auto falloffHeight = fogIn.volume(index).falloffHeight;
            const auto thinsOut = depths[index] > Zero<Float>() && falloffHeight > Zero<Float>()
                && stretches.to[index] - stretches.from[index] > ThinningHeights * falloffHeight;
            const auto isDeep = depths[index] > Fog::MaxOpticalDepth;
            if (isDeep || thinsOut)
            {
                const auto& volume = fogIn.lanesOf(index);
                const auto deepest =
                    Float8(std::min(depths[index] * (One<Float>() - ThinnedOut), Fog::MaxOpticalDepth));
                const auto distance = x1(
                    crossesForm(index)
                        ? formSpans[index].distancesAt(volume, originHeights, directionHeights, deepest)
                        : volume.distancesAt(originHeights, directionHeights, Float8(stretches.from[index]), deepest)
                );
                deepEnd = isDeep ? std::min(deepEnd, distance) : deepEnd;
                reaches[index] = std::min(reaches[index], distance);
            }
            if (fogIn.volume(index).isUneven() && depths[index] > Zero<Float>())
            {
                unevenVolumes |= One<UInt_32>() << index;
                unevenShares[index] = crossesForm(index)
                    ? fogIn.unevenShares(index, ray, formSpans[index])
                    : fogIn.unevenShares(index, ray, stretches.from[index], depths[index]);
                unevenDepths[index] = std::min(depths[index], Fog::MaxOpticalDepth)
                    / static_cast<Float>(Fog::UnevenPoints);
                auto smoothDepth = depths[index];
                if (fogIn.volume(index).wisps > Zero<Float>())
                {
                    wispyVolumes |= One<UInt_32>() << index;
                    if (fogIn.volume(index).isSoftEdged())
                    {
                        wispyEdges |= One<UInt_32>() << index;
                        edgeShares[index] = crossesForm(index)
                            ? fogIn.edgeShares(index, ray, formSpans[index])
                            : fogIn.edgeShares(index, ray, stretches.from[index], depths[index]);
                        smoothDepth *= horizontalSum(edgeShares[index]) / static_cast<Float>(Fog::UnevenPoints);
                    }
                }
                depths[index] *= horizontalSum(unevenShares[index]) / static_cast<Float>(Fog::UnevenPoints);
                if (((wispyVolumes >> index) & One<UInt_32>()) != Zero<UInt_32>())
                {
                    wispsDepth += depths[index] - smoothDepth;
                }
            }
        }
        end = std::min(max(select(crossed, reaches, Zero<Float8>())), deepEnd);
        const auto depth = horizontalSum(depths);
        shares = depth > Zero<Float>() ? depths / Float8(depth) : Zero<Float8>();
        passing = std::exp(-depth);
        // (a branch: few fogs have wisps)
        smoothPassing = wispyVolumes == Zero<UInt_32>() ? passing : std::exp(wispsDepth - depth);
    }

    bool FogWay::isFoggy() const noexcept
    {
        return end > begin;
    }

    Float FogWay::from() const noexcept
    {
        return begin;
    }

    Float FogWay::to() const noexcept
    {
        return end;
    }

    Float FogWay::middle() const noexcept
    {
        // the 8 cuts of the part that holds it, three times over
        const auto cuts = Float8(
            static_cast<Float>(1), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7), static_cast<Float>(8)
        ) * Float8(static_cast<Float>(1.0 / 9.0));
        constexpr auto Rounds = 3;
        const auto half = Float8(Half<Float>() * (One<Float>() + smoothPassing));
        auto from = begin;
        auto length = end - begin;
        for (auto round = 0; round < Rounds; ++round)
        {
            const auto before = smoothTransmittances(multiplyAdd(cuts, Float8(length), Float8(from))) > half;
            length *= static_cast<Float>(1.0 / 9.0);
            from += length * static_cast<Float>(std::popcount(static_cast<UInt_32>(isNegative(before))));
        }
        return from + Half<Float>() * length;
    }

    FogWay::Segments FogWay::segments(const PortalShafts* const shafts) const noexcept
    {
        // where the volumes begin (1) and end (-1) along the ray's part with fog, and the cuts (0)
        struct Bound
        {
            Float distance;
            int step;
        };
        std::array<Bound, 2 * Fog::MaxVolumes * FogSpans::Capacity + 2 * PortalShafts::Capacity> bounds;
        auto boundsCount = Zero<ASizeT>();
        const auto add = [&](const Float from, const Float to, const Float reach)
        {
            const auto first = std::max(from, begin);
            const auto last = std::min({to, reach, end});
            if (last > first)
            {
                bounds[boundsCount++] = {first, 1};
                bounds[boundsCount++] = {last, -1};
            }
        };
        for (auto index = Zero<ASizeT>(); index < fog->count(); ++index)
        {
            if (!(shares[index] > Zero<Float>()))
            {
                continue;
            }
            if (!crossesForm(index))
            {
                add(stretches.from[index], stretches.to[index], reaches[index]);
                continue;
            }
            const auto& spans = formSpans[index];
            for (auto span = Zero<ASizeT>(); span < spans.count; ++span)
            {
                add(spans.fromOf(span), spans.toOf(span), reaches[index]);
            }
        }

        // (a branch: few lights have shafts)
        if (shafts)
        {
            for (auto part = Zero<ASizeT>(); part < shafts->count; ++part)
            {
                for (const auto distance : {shafts->froms[part], shafts->tos[part]})
                {
                    if (distance > begin && distance < end)
                    {
                        bounds[boundsCount++] = {distance, 0};
                    }
                }
            }
        }

        Segments found;
        // a branch: most rays cross one volume
        if (boundsCount > Two<ASizeT>())
        {
            std::sort(
                bounds.begin(), bounds.begin() + static_cast<std::ptrdiff_t>(boundsCount),
                [](const Bound& a, const Bound& b) { return a.distance < b.distance; }
            );
        }
        auto inside = 0;
        for (auto index = Zero<ASizeT>(); index + One<ASizeT>() < boundsCount; ++index)
        {
            inside += bounds[index].step;
            const auto from = bounds[index].distance;
            const auto to = bounds[index + One<ASizeT>()].distance;
            if (inside == 0 || !(to > from))
            {
                continue;
            }
            if (found.count == Segments::Capacity)
            {
                found.tos[found.count - One<ASizeT>()] = to;
                continue;
            }
            found.froms[found.count] = from;
            found.tos[found.count] = to;
            ++found.count;
        }
        for (auto first = Zero<ASizeT>(); first < found.count; first += Float8::SIZE)
        {
            const auto before = smoothTransmittances(found.froms.block(first));
            const auto after = smoothTransmittances(found.tos.block(first));
            found.losses.block(first) = max(before - after, Zero<Float8>());
            found.depths.block(first) =
                max(log(before / max(after, Float8(std::numeric_limits<Float>::min()))), Zero<Float8>());
        }
        return found;
    }

    Float FogWay::transmittance() const noexcept
    {
        return passing;
    }

    Float FogWay::denseness() const noexcept
    {
        for (auto index = Zero<ASizeT>(); index < fog->count(); ++index)
        {
            if (shares[index] > Zero<Float>() && fog->depthAcross(index) > DenseFog)
            {
                return One<Float>();
            }
        }
        const auto depth = -std::log(std::max(smoothPassing, std::numeric_limits<Float>::min()));
        return clamp((depth - ThinFog) / (DenseFog - ThinFog), Zero<Float>(), One<Float>());
    }

    Float FogWay::shareOf(const ASizeT index) const noexcept
    {
        return shares[index];
    }

    Float3x8 FogWay::points(const Float8& distances) const noexcept
    {
        return multiplyAdd(
            Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin))
        );
    }

    Float FogWay::smoothTransmittance() const noexcept
    {
        return smoothPassing;
    }

    Float8 FogWay::transmittances(const Float8& distances) const noexcept
    {
        return exp(-opticalDepths(distances, Zero<UInt_32>()));
    }

    Float8 FogWay::smoothTransmittances(const Float8& distances) const noexcept
    {
        return exp(-opticalDepths(distances, wispyVolumes));
    }

    Float8 FogWay::opticalDepths(const Float8& distances, const UInt_32 evenedOut) const noexcept
    {
        auto sums = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < fog->count(); ++index)
        {
            const auto originHeights = Float8(y(ray.origin));
            const auto directionHeights = Float8(y(ray.direction));
            const auto stretch = FogStretch{Float8(stretches.from[index]), min(Float8(stretches.to[index]), distances)};
            const auto depths = crossesForm(index)
                ? formSpans[index].opticalDepthsTo(fog->lanesOf(index), originHeights, directionHeights, distances)
                : fog->lanesOf(index).opticalDepths(originHeights, directionHeights, stretch);
            if ((((unevenVolumes & ~evenedOut) >> index) & One<UInt_32>()) == Zero<UInt_32>())
            {
                // (the wisps evened out, a soft edge stays)
                if ((((wispyEdges & evenedOut) >> index) & One<UInt_32>()) == Zero<UInt_32>())
                {
                    sums += depths;
                    continue;
                }
            }
            const auto& partShares =
                ((evenedOut >> index) & One<UInt_32>()) != Zero<UInt_32>() ? edgeShares[index] : unevenShares[index];
            // each share over its part of the depth, as far as the distance reaches
            const auto part = Float8(unevenDepths[index]);
            for (auto point = Zero<ASizeT>(); point < Fog::UnevenPoints; ++point)
            {
                const auto before = part * Float8(static_cast<Float>(point));
                sums += clamp(depths - before, Zero<Float8>(), part) * Float8(partShares[point]);
            }
        }
        return sums;
    }

    bool FogWay::crossesForm(const ASizeT index) const noexcept
    {
        return ((crossedForms >> index) & One<UInt_32>()) != Zero<UInt_32>();
    }

    Float8 FogWay::within(const ASizeT index, const Float8& distances) const noexcept
    {
        return crossesForm(index)
            ? formSpans[index].sharesAt(distances)
            : select(
                  (distances >= Float8(stretches.from[index])) & (distances <= Float8(stretches.to[index])),
                  One<Float8>(), Zero<Float8>()
              );
    }

    Float8 FogWay::smoothDensities(const ASizeT index, const Float8& distances) const noexcept
    {
        const auto& lanes = fog->lanesOf(index);
        const auto inside = within(index, distances);
        auto densities = lanes.extinctions
            * lanes.heightShares(multiplyAdd(Float8(y(ray.direction)), distances, Float8(y(ray.origin))));
        if (fog->volume(index).isSoftEdged())
        {
            densities *= fog->edgeShares(index, points(distances));
        }
        return select(inside > Zero<Float8>(), densities * inside, Zero<Float8>());
    }

    Float8 FogWay::densities(const ASizeT index, const Float8& distances) const noexcept
    {
        if (!(fog->volume(index).wisps > Zero<Float>()))
        {
            return smoothDensities(index, distances);
        }
        const auto& lanes = fog->lanesOf(index);
        const auto inside = within(index, distances);
        const auto densities = lanes.extinctions
            * lanes.heightShares(multiplyAdd(Float8(y(ray.direction)), distances, Float8(y(ray.origin))))
            * fog->unevenShares(index, points(distances));
        return select(inside > Zero<Float8>(), densities * inside, Zero<Float8>());
    }
}
