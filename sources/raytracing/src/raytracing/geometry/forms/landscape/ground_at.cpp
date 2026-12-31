#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "../../../../stdafx.h"

#include <limits>

namespace raytracer
{
    std::optional<std::pair<Float, Float>> groundAt(const Mesh& ground, const Float x, const Float z) noexcept
    {
        const auto above = y(ground.getBounding().maximum) + One<Float>();
        const auto down = RayCast(
            Ray(Float4(x, above, z, One<Float>()), -OneY<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
            std::numeric_limits<Float>::max()
        );
        FacetIntersection hit;
        const auto distance = ground.findNearestIntersection(down, nullptr, hit);
        return distance < down.maxDistance ? std::optional(std::pair(above - distance, y(hit.msSurfaceNormal)))
                                           : std::nullopt;
    }
}
