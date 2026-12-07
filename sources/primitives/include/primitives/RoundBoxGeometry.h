#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A box around the origin with rounded edges and corners: the half extents include the rounding, whose radius is at
    // most the smallest of them (a sphere where it is all three) and at least 0.001 (a sharp box in effect). What a
    // ball of the radius covers whose center moves in the core, the smaller box. A closed convex solid: rays enter it
    // through front faces and leave through back faces, as a box's.
    struct [[nodiscard]] RoundBoxGeometry
    {
        Float4 halfExtents;
        Float radius;

        // The half extents of the core, also one axis per SoA vector for the test
        Float4 core;
        Float3x8 coreLanes;

        // A cube from -1 to 1 with a rounding of 0.2
        RoundBoxGeometry() noexcept;

        RoundBoxGeometry(const Float3& halfExtents, Float radius) noexcept;
    };

    AxisAlignedBoundingBox bounding(const RoundBoxGeometry& box) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const RoundBoxGeometry& box, const Float4& point) noexcept;

    // The span of the ray's line (its direction of any length) in the solid: where it enters it (x) and leaves it (y),
    // x > y where it misses, whether behind its start or ahead, without culling or reach: the span a CSG operand has
    Float4 crossings(const Ray& ray, const RoundBoxGeometry& box) noexcept;

    // The distance along the ray (its direction of any length) to the round box, as a box's test: the entry (a front
    // face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a ray
    // starts on it itself (originId); the ray's maxDistance where it misses. The squared distance from the core is
    // convex along the ray and a quadratic between the planes of the core's faces: the test finds the pieces in which
    // it falls below the squared radius and rises above it again, and solves those two.
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const RoundBoxGeometry& box, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, the core's less the
    // rounding (https://iquilezles.org/articles/distfunctions/, round box)
    [[nodiscard]] Float signedDistance(const RoundBoxGeometry& box, const Float4& point) noexcept;
}
