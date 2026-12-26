#pragma once

#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/fog/Fog.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
#include <vector>

namespace raytracer::test
{
    // Fogs, points and directions that the fog's tests share

    [[nodiscard]] inline Float4 pointOf(const double x, const double y, const double z)
    {
        return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
    }

    [[nodiscard]] inline Float4 directionOf(const double x, const double y, const double z)
    {
        return normalize3(Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>()));
    }

    // A rotation about a slanted axis, its axes as the columns
    [[nodiscard]] inline MFloat4x4 slantedAxes()
    {
        const auto w = directionOf(0.3, 0.8, -0.5);
        const auto u = normalize3(cross3(OneY<Float4>(), w));
        return transpose(MFloat4x4(u, cross3(w, u), w, OneW<Float4>()));
    }

    [[nodiscard]] inline FogVolume mist(const double distance)
    {
        FogVolume volume;
        volume.distance = static_cast<Float>(distance);
        return volume;
    }

    [[nodiscard]] inline FogVolume
    groundMist(const double distance, const double falloffHeight, const double baseHeight)
    {
        auto volume = mist(distance);
        volume.falloffHeight = static_cast<Float>(falloffHeight);
        volume.baseHeight = static_cast<Float>(baseHeight);
        return volume;
    }

    [[nodiscard]] inline FogVolume cloud(const FogShape shape, const double distance, const double softness)
    {
        auto volume = mist(distance);
        volume.shape = shape;
        volume.center = pointOf(0.5, 1, -0.4);
        volume.orientation = slantedAxes();
        volume.halfExtents = zeroW(pointOf(2, 0.7, 1.3));
        volume.softness = static_cast<Float>(softness);
        return volume;
    }

    // The form where the clouds are, a form from -1 to 1 filling their box
    [[nodiscard]] inline FogVolume formCloud(std::shared_ptr<const Form> form, const double distance)
    {
        auto volume = cloud(FogShape::Form, distance, 0);
        volume.form = std::move(form);
        return volume;
    }

    // How large the ball is that hollowBox leaves out
    inline constexpr auto HollowRadius = 0.8;

    // A box from -1 to 1 without a ball in its middle
    [[nodiscard]] inline std::shared_ptr<const Form> hollowBox()
    {
        TransformInfo smaller;
        smaller.scale = Float3(static_cast<Float>(HollowRadius));
        return std::make_shared<const CSGNode>(
            CSGOperation::Difference, CSGOperand(std::make_unique<const Box>()),
            CSGOperand(std::make_unique<const Sphere>(), smaller)
        );
    }

    // The cloud of the shape the hollow box leaves out of its own
    [[nodiscard]] inline FogVolume hollow(const double distance)
    {
        auto volume = cloud(FogShape::Ellipsoid, distance, 0);
        volume.halfExtents = volume.halfExtents * Float4(static_cast<Float>(HollowRadius));
        return volume;
    }

    // The density of a volume without wisps (nor a form) at a point, straight from its description
    [[nodiscard]] inline double densityAt(const FogVolume& volume, const Float4& point)
    {
        auto density = 1.0 / static_cast<double>(volume.distance);
        if (volume.falloffHeight > Zero<Float>())
        {
            density *= std::exp(
                -std::max(static_cast<double>(y(point) - volume.baseHeight), 0.0)
                / static_cast<double>(volume.falloffHeight)
            );
        }
        if (volume.shape == FogShape::Everywhere)
        {
            return density;
        }
        const auto axes = transpose(volume.orientation);
        const auto offset = zeroW(point - volume.center);
        const double local[3] = {
            static_cast<double>(dot3(axes.row0, offset) / x(volume.halfExtents)),
            static_cast<double>(dot3(axes.row1, offset) / y(volume.halfExtents)),
            static_cast<double>(dot3(axes.row2, offset) / z(volume.halfExtents))
        };
        const auto radius = volume.shape == FogShape::Box
            ? std::max({std::abs(local[0]), std::abs(local[1]), std::abs(local[2])})
            : std::sqrt(local[0] * local[0] + local[1] * local[1] + local[2] * local[2]);
        if (radius > 1.0)
        {
            return 0.0;
        }
        if (volume.softness > Zero<Float>())
        {
            const auto depth = std::min((1.0 - radius) / static_cast<double>(volume.softness), 1.0);
            density *= depth * depth * (3.0 - 2.0 * depth);
        }
        return density;
    }

    // The optical depth of the volumes along the ray up to the distance, by many steps
    [[nodiscard]] inline double
    opticalDepthBySteps(const std::vector<FogVolume>& volumes, const Ray& ray, const double distance)
    {
        constexpr auto Steps = 4000;
        auto sum = 0.0;
        for (auto step = 0; step < Steps; ++step)
        {
            const auto t = static_cast<Float>((step + 0.5) * distance / Steps);
            const auto point = ray.origin + ray.direction * Float4(t);
            for (const auto& volume : volumes)
            {
                sum += densityAt(volume, point);
            }
        }
        return sum * distance / Steps;
    }

    // Rays from around the origin in all directions, the same in every run
    [[nodiscard]] inline std::vector<Ray> someRays(const int count, const double spread)
    {
        std::mt19937 generator(7);
        std::uniform_real_distribution<double> even(-1.0, 1.0);
        std::vector<Ray> rays;
        while (static_cast<int>(rays.size()) < count)
        {
            const auto dx = even(generator);
            const auto dy = even(generator);
            const auto dz = even(generator);
            const auto squared = dx * dx + dy * dy + dz * dz;
            if (squared > 1.0 || squared < 0.01)
            {
                continue;
            }
            const auto origin =
                pointOf(spread * even(generator), spread * even(generator), spread * even(generator));
            rays.emplace_back(origin, directionOf(dx, dy, dz));
        }
        return rays;
    }
}
