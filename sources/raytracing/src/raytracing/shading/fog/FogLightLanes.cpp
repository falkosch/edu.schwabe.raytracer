#include "raytracing/shading/fog/FogLightLanes.h"
#include "../../../stdafx.h"

#include <limits>
#include <utility>

namespace raytracer
{
    FogLightLanes::FogLightLanes(std::vector<FogLight> lightsIn, const Float scatteringIn)
        : lights(std::move(lightsIn)), blocks((lights.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE),
          scattering(scatteringIn)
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

    Float8 FogLightLanes::brings(const ASizeT first, const Ray& ray, const FogWay::Segments& segments) const noexcept
    {
        const auto& [centers, sizesSquared, brightness] = blocks[first / Float8::SIZE];
        const auto direction = Float3x8(convert<Float3>(ray.direction));
        const auto toCenters = centers - Float3x8(convert<Float3>(ray.origin));
        const auto nearest = dot(toCenters, direction);
        const auto across = toCenters - direction * nearest;
        const auto offsets =
            vectorization::sqrt(max(dot(across, across) + sizesSquared, Float8(std::numeric_limits<Float>::min())));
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
            const auto density = segments.depths[segment] / std::max(to - from, std::numeric_limits<Float>::min());
            sum = multiplyAdd(max(angles, Zero<Float8>()), Float8(density), sum);
        }
        return sum * brightness / offsets * Float8(scattering);
    }
}
