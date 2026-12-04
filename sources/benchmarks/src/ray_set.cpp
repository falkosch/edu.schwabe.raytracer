#include "ray_set.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

namespace benchmarks
{
    namespace
    {
        constexpr std::mt19937::result_type RandomSeed{0x5eed1234u};
    }

    RaySet createCoherentRays(const AxisAlignedBoundingBox& bounding)
    {
        const auto minimum = bounding.minimum;
        const auto size = extents(bounding);
        const auto diagonal = length3(size);
        const auto boxCenter = center(bounding);
        const auto eye = Float4(x(boxCenter), y(boxCenter), z(minimum) - Two<Float>() * diagonal, One<Float>());

        auto rays = RaySet{.name = "coherent", .rayCasts = {}};
        rays.rayCasts.reserve(CoherentResolution * CoherentResolution);

        const auto step = One<Float>() / static_cast<Float>(CoherentResolution);
        for (auto row = ASizeT{0}; row < CoherentResolution; ++row)
        {
            for (auto column = ASizeT{0}; column < CoherentResolution; ++column)
            {
                const auto u = (static_cast<Float>(column) + Half<Float>()) * step;
                const auto v = (static_cast<Float>(row) + Half<Float>()) * step;
                const auto target =
                    Float4(x(minimum) + u * x(size), y(minimum) + v * y(size), z(minimum), One<Float>());
                const auto toTarget = target - eye;
                rays.rayCasts.emplace_back(
                    Ray(eye, normalize3(toTarget)), cullingOrientationToMask(-1), Zero<Size2>(),
                    length3(toTarget) + diagonal
                );
            }
        }
        return rays;
    }

    RaySet createIncoherentRays(const AxisAlignedBoundingBox& bounding)
    {
        const auto minimum = bounding.minimum;
        const auto size = extents(bounding);
        const auto diagonal = length3(size);

        auto generator = std::mt19937{RandomSeed};
        auto uniform = [&generator]
        {
            return static_cast<Float>(generator() >> 8) * static_cast<Float>(1.0 / 16777216.0);
        };

        auto rays = RaySet{"incoherent", {}};
        rays.rayCasts.reserve(IncoherentRayCount);

        for (auto i = ASizeT{0}; i < IncoherentRayCount; ++i)
        {
            const auto origin = Float4(
                x(minimum) + uniform() * x(size), y(minimum) + uniform() * y(size),
                z(minimum) + uniform() * z(size), One<Float>()
            );
            const auto cosTheta = Two<Float>() * uniform() - One<Float>();
            const auto sinTheta = std::sqrt(std::max(Zero<Float>(), One<Float>() - cosTheta * cosTheta));
            const auto phi = Two<Float>() * std::numbers::pi_v<Float> * uniform();
            const auto direction = Float4(sinTheta * std::cos(phi), sinTheta * std::sin(phi), cosTheta, Zero<Float>());
            rays.rayCasts.emplace_back(Ray(origin, direction), cullingOrientationToMask(0), Zero<Size2>(),
                                       diagonal);
        }
        return rays;
    }
}
