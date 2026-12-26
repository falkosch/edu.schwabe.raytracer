#include "raytracing/shading/fog/Fog.h"
#include "../../../stdafx.h"

#include <shading/sampling.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // A seed from a ray's numbers
        [[nodiscard]] UInt_32 seedOf(const Ray& ray) noexcept
        {
            auto seed = Zero<UInt_32>();
            for (const auto value : {x(ray.origin), y(ray.origin), z(ray.origin), x(ray.direction), y(ray.direction),
                                     z(ray.direction)})
            {
                seed = deriveSeed(seed, std::bit_cast<UInt_32>(static_cast<Float_32>(value)));
            }
            return seed;
        }

        // The variance of the mean of 8 independent values per the sum of the squares of their 6 second differences:
        // each of these has 6 times the variance of a value
        constexpr auto BendsToVariance = static_cast<Float>(1.0 / (6 * 6 * 8));

        // The squared distance between the places, in wisps, from which on they are about as good as random ones: fitted
        // to the bias of rays 1 to 100 wisps long
        constexpr auto RandomSpacingSquared = static_cast<Float>(11);
    }

    Fog::Fog(const std::span<const FogVolume> volumesIn)
    {
        for (const auto& volume : volumesIn)
        {
            if (volumes.size() < MaxVolumes && volume.isVisible())
            {
                volumes.push_back(volume);
            }
        }
        for (auto index = Zero<ASizeT>(); index < volumes.size(); ++index)
        {
            const auto& volume = volumes[index];
            if (volume.shape == FogShape::Form)
            {
                forms[index] = std::make_unique<const FogForm>(volume);
            }
            const auto bounds = forms[index] ? forms[index]->boxOf(volume) : volume;
            all.set(index, bounds);
            if (bounds.shape != FogShape::Everywhere)
            {
                const auto thickness = Two<Float>() * min3(bounds.halfExtents);
                const auto isFalling = volume.falloffHeight > Zero<Float>();
                depthsAcross[index] =
                    (isFalling ? std::min(thickness, volume.falloffHeight) : thickness) / volume.distance;
            }
            if (volume.wisps > Zero<Float>() && volume.wispSize > Zero<Float>())
            {
                noises[index] = std::make_unique<const WispNoise>(volume.wispSeed);
            }
            special |= volume.isUneven() || forms[index];
        }
        for (auto index = Zero<ASizeT>(); index < volumes.size(); ++index)
        {
            each[index] = all.broadcast(index);
        }
    }

    ASizeT Fog::count() const noexcept
    {
        return volumes.size();
    }

    const FogVolume& Fog::volume(const ASizeT index) const noexcept
    {
        return volumes[index];
    }

    const FogVolumeLanes& Fog::volumeLanes() const noexcept
    {
        return all;
    }

    const FogVolumeLanes& Fog::lanesOf(const ASizeT index) const noexcept
    {
        return each[index];
    }

    Float Fog::depthAcross(const ASizeT index) const noexcept
    {
        return depthsAcross[index];
    }

    bool Fog::hasForm(const ASizeT index) const noexcept
    {
        return forms[index] != nullptr;
    }

    void
    Fog::crossForm(const ASizeT index, const Ray& ray, const Float reach, FogSpans& spansOut) const noexcept
    {
        forms[index]->cross(ray, reach, spansOut);
        spansOut.measure(each[index], Float8(y(ray.origin)), Float8(y(ray.direction)));
    }

    template <bool WithWisps>
    Float Fog::specialDepth(
        const ASizeT index, const Ray& ray, const Float from, const Float to, const Float opticalDepth
    ) const noexcept
    {
        const auto isUneven = WithWisps ? volumes[index].isUneven() : volumes[index].isSoftEdged();
        // the soft edge alone at the places' middles, without the wisps
        const auto edgeSharesAt = [&](const Float8& distances)
        {
            return edgeShares(
                index,
                multiplyAdd(
                    Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin))
                )
            );
        };
        const auto originHeights = Float8(y(ray.origin));
        const auto directionHeights = Float8(y(ray.direction));
        if (!forms[index])
        {
            if (!isUneven)
            {
                return opticalDepth;
            }
            const auto shares = WithWisps
                ? unevenShares(index, ray, from, opticalDepth)
                : edgeSharesAt(each[index].distancesAt(
                      originHeights, directionHeights, Float8(from), unevenPlaces(index, ray, opticalDepth, false)
                  ));
            return opticalDepth * (horizontalSum(shares) / static_cast<Float>(UnevenPoints));
        }
        FogSpans spans;
        crossForm(index, ray, to, spans);
        if (!isUneven || !(spans.opticalDepth > Zero<Float>()))
        {
            return spans.opticalDepth;
        }
        const auto shares = WithWisps
            ? unevenShares(index, ray, spans)
            : edgeSharesAt(spans.distancesAt(
                  each[index], originHeights, directionHeights,
                  unevenPlaces(index, ray, spans.opticalDepth, false)
              ));
        return spans.opticalDepth * (horizontalSum(shares) / static_cast<Float>(UnevenPoints));
    }

    // not inlined: within the shadow rays' loops it took the scenes without fog 1 to 3 % more CPU time
    ARCH_NOINLINE Float Fog::transmittance(const Ray& ray, const Float distance) const noexcept
    {
        // the volumes side by side in the lanes
        const auto stretch = all.cross(
            Float3x8(convert<Float3>(ray.origin)), Float3x8(convert<Float3>(ray.direction)), Float8(distance)
        );
        auto depths = all.opticalDepths(Float8(y(ray.origin)), Float8(y(ray.direction)), stretch);
        if (special)
        {
            for (auto index = Zero<ASizeT>(); index < volumes.size(); ++index)
            {
                if (depths[index] > Zero<Float>())
                {
                    depths[index] =
                        specialDepth<true>(index, ray, stretch.from[index], stretch.to[index], depths[index]);
                }
            }
        }
        return std::exp(-horizontalSum(depths));
    }

    Float8 Fog::transmittances(
        const Float3x8& origins, const Float3x8& directions, const Float8& distances
    ) const noexcept
    {
        return passing<true>(origins, directions, distances);
    }

    Float8 Fog::smoothTransmittances(
        const Float3x8& origins, const Float3x8& directions, const Float8& distances
    ) const noexcept
    {
        return passing<false>(origins, directions, distances);
    }

    template <bool WithWisps>
    Float8
    Fog::passing(const Float3x8& origins, const Float3x8& directions, const Float8& distances) const noexcept
    {
        auto sums = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < volumes.size(); ++index)
        {
            const auto& lanes = each[index];
            const auto stretch = lanes.cross(origins, directions, distances);
            auto depths = lanes.opticalDepths(origins.soaY, directions.soaY, stretch);
            if (forms[index] || (WithWisps ? volumes[index].isUneven() : volumes[index].isSoftEdged()))
            {
                // the rays one by one, the places along each in lanes
                for (auto lane = Zero<ASizeT>(); lane < Float3x8::SIZE_SOA; ++lane)
                {
                    if (depths[lane] > Zero<Float>())
                    {
                        const auto ray =
                            Ray(convert<Float4>(aos(origins, lane)), convert<Float4>(aos(directions, lane)));
                        depths[lane] =
                            specialDepth<WithWisps>(index, ray, stretch.from[lane], stretch.to[lane], depths[lane]);
                    }
                }
            }
            sums += depths;
        }
        return exp(-sums);
    }

    Float8 Fog::edgeShares(const ASizeT index, const Float3x8& points) const noexcept
    {
        if (!volumes[index].isSoftEdged())
        {
            return One<Float8>();
        }
        return forms[index] ? forms[index]->edgeShares(points) : each[index].edgeShares(points);
    }

    Float8 Fog::unevenShares(const ASizeT index, const Float3x8& points) const noexcept
    {
        auto shares = edgeShares(index, points);
        if (noises[index])
        {
            const auto& volume = volumes[index];
            shares *= multiplyAdd(
                noises[index]->at(points * Float8(One<Float>() / volume.wispSize)), Float8(volume.wisps), One<Float8>()
            );
        }
        return shares;
    }

    Float8 Fog::unevenShares(
        const ASizeT index, const Ray& ray, const Float from, const Float opticalDepth
    ) const noexcept
    {
        const auto distances = each[index].distancesAt(
            Float8(y(ray.origin)), Float8(y(ray.direction)), Float8(from), unevenPlaces(index, ray, opticalDepth, true)
        );
        return unevenSharesAt(index, ray, distances, opticalDepth);
    }

    Float8 Fog::unevenShares(const ASizeT index, const Ray& ray, const FogSpans& spans) const noexcept
    {
        const auto distances = spans.distancesAt(
            each[index], Float8(y(ray.origin)), Float8(y(ray.direction)),
            unevenPlaces(index, ray, spans.opticalDepth, true)
        );
        return unevenSharesAt(index, ray, distances, spans.opticalDepth);
    }

    Float8 Fog::unevenSharesAt(
        const ASizeT index, const Ray& ray, const Float8& distances, const Float opticalDepth
    ) const noexcept
    {
        const auto shares = unevenShares(
            index,
            multiplyAdd(Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin)))
        );
        if (!noises[index])
        {
            return shares;
        }
        // The mean of e^(-depth) over the shifts is e^(-mean + variance / 2), about: half the variance of the depth is
        // added to it. The variance of the shares' mean by their second differences, which leave the slope of a soft
        // edge out: the middle lanes' (1 to 6) less the mean of their neighbours'.
        const auto lower = lowerHalf(shares);
        const auto upper = upperHalf(shares);
        const auto above = Float8(
            blend<false, false, false, true>(yzwx(lower), xxxx(upper)),
            blend<false, false, false, true>(yzwx(upper), Zero<Float4>())
        );
        const auto below = Float8(wxyz(lower), blend<true, false, false, false>(wxyz(upper), wwww(lower)));
        const auto bends = (above + below - Float8(Two<Float>()) * shares) * Float8(
            Float4(Zero<Float>(), One<Float>(), One<Float>(), One<Float>()),
            Float4(One<Float>(), One<Float>(), One<Float>(), Zero<Float>())
        );
        const auto variance = horizontalSum(bends * bends) * BendsToVariance;
        // Evenly spread places closer than the wisps are wide find the mean far better than random ones, of which that
        // is the variance
        const auto spacing = (distances[7] - distances[0]) / (static_cast<Float>(7) * volumes[index].wispSize);
        const auto random = sqr(spacing) / (sqr(spacing) + RandomSpacingSquared);
        const auto mean = horizontalSum(shares) / static_cast<Float>(UnevenPoints);
        const auto added = Half<Float>() * random * variance * std::min(opticalDepth, MaxOpticalDepth);
        return mean > Zero<Float>() ? shares * Float8(One<Float>() + added / mean) : shares;
    }

    Float8 Fog::unevenPlaces(
        const ASizeT index, const Ray& ray, const Float opticalDepth, const bool shifted
    ) const noexcept
    {
        // (nothing shows through more than MaxOpticalDepth: the places lie before that)
        const auto depth = std::min(opticalDepth, MaxOpticalDepth);
        // (a branch: a soft edge alone is smooth enough for the middles, without the noise of a shift)
        const auto shift = shifted && noises[index] ? x(sequencePoint2D(seedOf(ray), Zero<ASizeT>())) : Half<Float>();
        return (Float8(
            static_cast<Float>(0), static_cast<Float>(1), static_cast<Float>(2), static_cast<Float>(3),
            static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        ) + Float8(shift)) * Float8(depth / static_cast<Float>(UnevenPoints));
    }
}
