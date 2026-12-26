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
            all.set(index, forms[index] ? forms[index]->boxOf(volume) : volume);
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

    Float Fog::specialDepth(
        const ASizeT index, const Ray& ray, const Float from, const Float to, const Float opticalDepth
    ) const noexcept
    {
        const auto isUneven = volumes[index].isUneven();
        if (!forms[index])
        {
            return isUneven
                ? opticalDepth * (horizontalSum(unevenShares(index, ray, from, opticalDepth))
                                  / static_cast<Float>(UnevenPoints))
                : opticalDepth;
        }
        FogSpans spans;
        crossForm(index, ray, to, spans);
        return isUneven && spans.opticalDepth > Zero<Float>()
            ? spans.opticalDepth * (horizontalSum(unevenShares(index, ray, spans)) / static_cast<Float>(UnevenPoints))
            : spans.opticalDepth;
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
                        specialDepth(index, ray, stretch.from[index], stretch.to[index], depths[index]);
                }
            }
        }
        return std::exp(-horizontalSum(depths));
    }

    Float8 Fog::transmittances(
        const Float3x8& origins, const Float3x8& directions, const Float8& distances
    ) const noexcept
    {
        auto sums = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < volumes.size(); ++index)
        {
            const auto& lanes = each[index];
            const auto stretch = lanes.cross(origins, directions, distances);
            auto depths = lanes.opticalDepths(origins.soaY, directions.soaY, stretch);
            if (forms[index] || volumes[index].isUneven())
            {
                // the rays one by one, the places along each in lanes
                for (auto lane = Zero<ASizeT>(); lane < Float3x8::SIZE_SOA; ++lane)
                {
                    if (depths[lane] > Zero<Float>())
                    {
                        const auto ray =
                            Ray(convert<Float4>(aos(origins, lane)), convert<Float4>(aos(directions, lane)));
                        depths[lane] =
                            specialDepth(index, ray, stretch.from[lane], stretch.to[lane], depths[lane]);
                    }
                }
            }
            sums += depths;
        }
        return exp(-sums);
    }

    Float8 Fog::unevenShares(const ASizeT index, const Float3x8& points) const noexcept
    {
        auto shares = each[index].edgeShares(points);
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
            Float8(y(ray.origin)), Float8(y(ray.direction)), Float8(from), unevenPlaces(index, ray, opticalDepth)
        );
        return unevenShares(
            index,
            multiplyAdd(Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin)))
        );
    }

    Float8 Fog::unevenShares(const ASizeT index, const Ray& ray, const FogSpans& spans) const noexcept
    {
        const auto distances = spans.distancesAt(
            each[index], Float8(y(ray.origin)), Float8(y(ray.direction)), unevenPlaces(index, ray, spans.opticalDepth)
        );
        return unevenShares(
            index,
            multiplyAdd(Float3x8(convert<Float3>(ray.direction)), distances, Float3x8(convert<Float3>(ray.origin)))
        );
    }

    Float8 Fog::unevenPlaces(const ASizeT index, const Ray& ray, const Float opticalDepth) const noexcept
    {
        // (nothing shows through more than MaxOpticalDepth: the places lie before that)
        const auto depth = std::min(opticalDepth, MaxOpticalDepth);
        // (a branch: a soft edge alone is smooth enough for the middles, without the noise of a shift)
        const auto shift = noises[index] ? x(sequencePoint2D(seedOf(ray), Zero<ASizeT>())) : Half<Float>();
        return (Float8(
            static_cast<Float>(0), static_cast<Float>(1), static_cast<Float>(2), static_cast<Float>(3),
            static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        ) + Float8(shift)) * Float8(depth / static_cast<Float>(UnevenPoints));
    }
}
