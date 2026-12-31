#include "raytracing/geometry/forms/landscape/find_fall.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "raytracing/geometry/forms/landscape/outline_distances.h"

#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        // The ways that are tried to either side
        constexpr auto Ways = 6;

        // From where on along it the ground carries it: its foot's roots or branches hold it above what is nearer
        constexpr auto CarriedFrom = static_cast<Float>(0.3);

        // The steepest slope along which it stays
        constexpr auto Steepest = static_cast<Float>(40);
    }

    std::optional<FallPlace> findFall(
        const Mesh& ground, const Float2& size, const std::span<const LevelClearing> clearings,
        const PlantGrid& standing, const Float4& foot, const Float length, const Float crownRadius,
        const Float distance, const Float direction, const Float spread, const bool overEdge
    )
    {
        const auto lanes = Float8(Float4(1, 2, 3, 4), Float4(5, 6, 7, 8));
        const auto half = Half<Float2>() * size;
        // (what stands closer to its foot than that stood beside it)
        const auto steps = max(static_cast<int>(std::ceil(length / (static_cast<Float>(8) * distance))), 1);
        const auto step = length / static_cast<Float>(8 * steps);
        for (auto way = 0; way <= 2 * Ways; ++way)
        {
            // by turns to either side
            const auto off = static_cast<Float>((way + 1) / 2 * (way % 2 == 0 ? 1 : -1)) / static_cast<Float>(Ways);
            const auto angle = (direction + spread * off) * Pi<Float>() / static_cast<Float>(180);
            const auto wayX = vectorization::cos(angle);
            const auto wayZ = vectorization::sin(angle);
            auto free = true;
            auto rise = -std::numeric_limits<Float>::infinity();
            for (auto block = 0; block < steps && free; ++block)
            {
                const auto along = (Float8(static_cast<Float>(8 * block)) + lanes) * Float8(step);
                const auto xs = Float8(x(foot)) + along * Float8(wayX);
                const auto zs = Float8(z(foot)) + along * Float8(wayZ);
                free = overEdge || allTrue((abs(xs) < Float8(x(half))) & (abs(zs) < Float8(y(half))));
                for (const auto& clearing : clearings)
                {
                    free = free && (clearing.outline.empty() || allTrue(
                        outlineDistances(clearing.outline, xs, zs) >= Float8(clearing.margin + crownRadius)
                    ));
                }
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE && free; ++lane)
                {
                    const auto far = along[lane];
                    free = !(far > Two<Float>() * distance) || !standing.anyNearer(xs[lane], zs[lane], distance);
                    if (free && far >= CarriedFrom * length)
                    {
                        const auto under = groundAt(ground, xs[lane], zs[lane]);
                        free = overEdge || under.has_value();
                        rise = under ? max(rise, (under->first - y(foot)) / far) : rise;
                    }
                }
            }
            if (!free)
            {
                continue;
            }
            // (level where it lies over the edge)
            const auto carried = rise > -std::numeric_limits<Float>::infinity();
            const auto slope = carried
                                   ? vectorization::atan2(One<Float>(), rise) * static_cast<Float>(180) / Pi<Float>()
                                   : Zero<Float>();
            if (std::abs(slope) <= Steepest)
            {
                return FallPlace{direction + spread * off, slope};
            }
        }
        return std::nullopt;
    }
}
