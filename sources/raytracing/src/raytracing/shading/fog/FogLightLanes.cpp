#include "raytracing/shading/fog/FogLightLanes.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace raytracer
{
    namespace
    {
        [[nodiscard]] Float meanDensity(const FogWay::Segments& segments, const ASizeT segment) noexcept
        {
            return segments.depths[segment]
                / std::max(segments.tos[segment] - segments.froms[segment], std::numeric_limits<Float>::min());
        }
    }

    FogLightLanes::FogLightLanes(
        std::vector<FogLight> lightsIn, const Float scatteringIn, const Float evenShareIn
    )
        : lights(std::move(lightsIn)), blocks((lights.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE),
          scattering(scatteringIn), evenShare(evenShareIn)
    {
        for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
        {
            const auto& light = lights[index];
            auto& block = blocks[index / Float8::SIZE];
            const auto lane = index % Float8::SIZE;
            block.centers.soaX[lane] = x(light.center);
            block.centers.soaY[lane] = y(light.center);
            block.centers.soaZ[lane] = z(light.center);
            block.sizesSquared[lane] = light.sizeSquared;
            block.brightness[lane] = light.brightness;
        }
    }

    ASizeT FogLightLanes::size() const noexcept
    {
        return lights.size();
    }

    const FogLight& FogLightLanes::operator[](const ASizeT index) const noexcept
    {
        return lights[index];
    }

    FogLightLanes::Distances FogLightLanes::distancesOf(const Block& block, const Ray& ray) noexcept
    {
        const auto direction = Float3x8(convert<Float3>(ray.direction));
        const auto toCenters = block.centers - Float3x8(convert<Float3>(ray.origin));
        const auto nearest = dot(toCenters, direction);
        const auto across = toCenters - direction * nearest;
        return {
            vectorization::sqrt(
                max(dot(across, across) + block.sizesSquared, Float8(std::numeric_limits<Float>::min()))
            ),
            nearest
        };
    }

    Float8 FogLightLanes::brings(const ASizeT first, const Ray& ray, const FogWay::Segments& segments) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        const auto [offsets, nearest] = distancesOf(block, ray);
        // the falloff's integral over each segment (the angle that it is seen under, per the offset) times its mean
        // density
        auto sum = Zero<Float8>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            const auto from = segments.froms[segment];
            const auto to = segments.tos[segment];
            // (the library's atan2 takes x first)
            const auto angles = vectorization::atan2(offsets, Float8(to) - nearest)
                - vectorization::atan2(offsets, Float8(from) - nearest);
            sum = multiplyAdd(max(angles, Zero<Float8>()), Float8(meanDensity(segments, segment)), sum);
        }
        return sum * block.brightness / offsets * Float8(scattering);
    }

    Float8 FogLightLanes::expects(
        const ASizeT first, const Ray& ray, const FogWay& way, const Float8& brought
    ) const noexcept
    {
        const auto nearest = distancesOf(blocks[first / Float8::SIZE], ray).along;
        return brought * Float8(evenShare)
            * way.smoothTransmittances(clamp(nearest, Float8(way.from()), Float8(way.to())));
    }

    Float8 FogLightLanes::bringsAtMost(const ASizeT first, const Ray& ray, const Float density) const noexcept
    {
        const auto& block = blocks[first / Float8::SIZE];
        return Float8(density * scattering) * block.brightness / distancesOf(block, ray).across;
    }

    Float FogLightLanes::densityOf(const FogWay::Segments& segments) noexcept
    {
        // (the angles over all segments add up to at most a half turn, so the densest one's density is what counts; a
        // little more for the rounding)
        constexpr auto Margin = static_cast<Float>(1.001);
        auto densest = Zero<Float>();
        for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
        {
            densest = std::max(densest, meanDensity(segments, segment));
        }
        return Margin * Pi<Float>() * densest;
    }
}
