#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // The quartic sphere x^4 + y^4 + z^4 = 1: a sphere on the way to the box from -1 to 1 that it touches in the middle
    // of each face, without flat parts or edges. A closed convex solid: rays enter it through front faces and leave
    // through back faces, as a sphere's. It has no parameters.
    struct [[nodiscard]] QuarticSphereGeometry
    {
    };

    AxisAlignedBoundingBox bounding(const QuarticSphereGeometry& sphere) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const QuarticSphereGeometry& sphere, const Float4& point) noexcept;

    // The span of the ray's line (its direction of any length) in the solid: where it enters it (x) and leaves it (y),
    // x > y where it misses, whether behind its start or ahead, without culling or reach: the span a CSG operand has
    Float4 crossings(const Ray& ray, const QuarticSphereGeometry& sphere) noexcept;

    // The distance along the ray (its direction of any length) to the quartic sphere, as a sphere's test: the entry (a
    // front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a
    // ray starts on it itself (originId); the ray's maxDistance where it misses. The quartic is convex along the ray:
    // its lowest point tells whether the ray hits, and a few steps from there to either side where.
    [[nodiscard]] Float nearestIntersection(
        const RayCast& rayCast, const QuarticSphereGeometry& sphere, Size2::ValueType originId
    ) noexcept;

    // A signed distance bound of a point (its w ignored) from the surface, negative inside, 0 on it: the norm in which
    // the surface's points have the length 1, (x^4 + y^4 + z^4)^(1/4), less 1. Not exact: its slope is 1 along the axes
    // and less elsewhere (down to 3^(-1/4) = 0.76 along the diagonals), so the surface is at least this far away, and
    // next to it at most 1.32 times as far.
    [[nodiscard]] Float signedDistance(const QuarticSphereGeometry& sphere, const Float4& point) noexcept;
}
