#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A disc of radius 1 around the origin in the plane y = 0. It has no thickness and shows from both sides, as the
    // limit of a flat cylinder: a ray that crosses it enters and leaves it at once. Its hit is the face the ray comes
    // from, a front face with the outward normal of that side (+y above, -y below), unless only front faces are culled
    // (a ray inside a transmissive object): then the face it leaves through, a back face. It has no parameters.
    struct [[nodiscard]] DiscGeometry
    {
    };

    AxisAlignedBoundingBox bounding(const DiscGeometry& disc) noexcept;

    // The face of the disc the ray hits: the side it comes from (a front face, its outward normal towards the ray),
    // or where front faces are culled the side it leaves through (a back face)
    Float4 normalAt(const DiscGeometry& disc, const RayCast& rayCast) noexcept;

    // The distance along the ray (its direction of any length) to the unit disc in the plane y = 0: the ray's
    // maxDistance where it misses it (parallel, behind it, outside the radius, out of reach) and for a ray that starts
    // on the disc itself (originId), which can't meet it again
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const DiscGeometry& disc, Size2::ValueType originId) noexcept;

    // The distance of a point (its w ignored) from the disc: exact, and never negative, as the disc has no inside (0 on
    // it): from its plane above and below it, from its rim beyond that
    [[nodiscard]] Float signedDistance(const DiscGeometry& disc, const Float4& point) noexcept;
}
