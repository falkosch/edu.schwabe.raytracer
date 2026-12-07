#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A cylinder around the y axis from y = -1 to y = 1 whose rims are rounded by the radius rounding, at most its own
    // radius and 1 (a capsule where it is the cylinder's radius, a sphere where that is 1) and at least 0.001 (a sharp
    // cylinder in effect). What a ball of the rounding
    // covers whose center moves in the core, the smaller cylinder. A closed convex solid: rays enter it through front
    // faces and leave through back faces, as a sphere's.
    struct [[nodiscard]] RoundedCylinderGeometry
    {
        Float radius;
        Float rounding;

        // A cylinder of radius 1 with a rounding of 0.2
        RoundedCylinderGeometry() noexcept;

        RoundedCylinderGeometry(Float radius, Float rounding) noexcept;
    };

    AxisAlignedBoundingBox bounding(const RoundedCylinderGeometry& cylinder) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const RoundedCylinderGeometry& cylinder, const Float4& point) noexcept;

    // The span of the ray's line (its direction of any length) in the solid: where it enters it (x) and leaves it (y),
    // x > y where it misses, whether behind its start or ahead, without culling or reach: the span a CSG operand has
    Float4 crossings(const Ray& ray, const RoundedCylinderGeometry& cylinder) noexcept;

    // The distance along the ray (its direction of any length) to the rounded cylinder, as a sphere's test: the entry
    // (a front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where
    // a ray starts on it itself (originId); the ray's maxDistance where it misses. The ray's span in the sharp
    // cylinder, and where that begins or ends at a rim, the way on to the rim's torus: the squared distance from the
    // core is convex along the ray, and a parabola that touches it finds the torus in a few steps.
    [[nodiscard]] Float nearestIntersection(
        const RayCast& rayCast, const RoundedCylinderGeometry& cylinder, Size2::ValueType originId
    ) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, the core's less the
    // rounding (https://iquilezles.org/articles/distfunctions/, rounded cylinder)
    [[nodiscard]] Float signedDistance(const RoundedCylinderGeometry& cylinder, const Float4& point) noexcept;
}
