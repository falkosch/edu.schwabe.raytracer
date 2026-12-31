#include "raytracing/geometry/forms/landscape/outline_distances.h"
#include "../../../../stdafx.h"

#include <limits>

namespace raytracer
{
    // To the nearest edge, and inside where a ray along x crosses the edges an odd number of times
    Float8 outlineDistances(const std::vector<Float2>& outline, const Float8& xs, const Float8& zs) noexcept
    {
        auto nearest = Float8(std::numeric_limits<Float>::max());
        auto inside = Zero<Float8>() != Zero<Float8>();
        for (auto corner = Zero<ASizeT>(); corner < outline.size(); ++corner)
        {
            const auto from = outline[corner];
            const auto to = outline[(corner + One<ASizeT>()) % outline.size()];
            const auto along = to - from;
            const auto fromX = Float8(x(from));
            const auto offsetX = xs - fromX;
            const auto offsetZ = zs - Float8(y(from));
            const auto alongX = Float8(x(along));
            const auto alongZ = Float8(y(along));
            const auto squared = max(dot(along, along), std::numeric_limits<Float>::min());
            const auto share = clamp(
                (offsetX * alongX + offsetZ * alongZ) / Float8(squared), Zero<Float8>(), One<Float8>()
            );
            nearest = min(nearest, sqr(offsetX - share * alongX) + sqr(offsetZ - share * alongZ));
            // (each corner belongs to one of its two edges; an edge along x crosses no such ray, whatever its 0 / 0)
            const auto crosses = (Float8(y(from)) > zs) ^ (Float8(y(to)) > zs);
            inside = inside ^ (crosses & (xs < fromX + offsetZ / alongZ * alongX));
        }
        return select(inside, Zero<Float8>(), sqrt(nearest));
    }
}
