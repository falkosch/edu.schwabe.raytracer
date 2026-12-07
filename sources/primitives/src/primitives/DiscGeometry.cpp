#include "primitives/DiscGeometry.h"
#include "../stdafx.h"

namespace primitives
{
    AxisAlignedBoundingBox bounding(const DiscGeometry&) noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), Zero<Float>(), NegativeOne<Float>(), One<Float>()),
            Float4(One<Float>(), Zero<Float>(), One<Float>(), One<Float>())
        );
    }

    Float4 normalAt(const DiscGeometry&, const RayCast& rayCast) noexcept
    {
        const auto fromAbove = yyyy(rayCast.ray.direction) < Zero<Float4>();
        return select(fromAbove ^ frontfaceCulledv(rayCast), OneY<Float4>(), -OneY<Float4>());
    }

    Float nearestIntersection(const RayCast& rayCast, const DiscGeometry&, const Size2::ValueType originId) noexcept
    {
        const auto& direction = rayCast.ray.direction;
        // where front and back faces are culled, nothing of it shows
        if (selfOcclusion(rayCast, originId) || (frontfaceCulled(rayCast) && backfaceCulled(rayCast))
            || !(vectorization::abs(y(direction)) > Zero<Float>()))
        {
            return rayCast.maxDistance;
        }
        const auto t = -yyyy(rayCast.ray.origin) / yyyy(direction);
        // within the radius: the hit's distance from the axis
        const auto radial =
            multiplyAdd(direction, t, rayCast.ray.origin) * Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        const auto hits = (t > Zero<Float4>()) & ~outOfReach(rayCast, t) & (dot3v(radial, radial) <= One<Float4>());
        return x(select(hits, t, Float4(rayCast.maxDistance)));
    }

    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Float signedDistance(const DiscGeometry&, const Float4& point) noexcept
    {
        // beyond the rim across the axis, and off the plane along it
        const auto beyondRim = max(length3v(point * Across) - One<Float4>(), Zero<Float4>());
        const auto height = yyyy(point);
        return x(sqrt(multiplyAdd(beyondRim, beyondRim, height * height)));
    }
}
