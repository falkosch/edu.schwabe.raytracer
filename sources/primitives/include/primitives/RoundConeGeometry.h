#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A round cone around the y axis from y = -1 to y = 1: a sphere of the radius bottomRadius at the bottom, one of
    // topRadius at the top, and the cone tangent to both between them, the convex hull of the spheres (a capsule for
    // equal radii). The radii are at most 1; with a radius of 1 the sphere fills the form and holds the other one. A
    // closed convex solid: rays enter it through front faces and leave through back faces, as a sphere's.
    struct [[nodiscard]] RoundConeGeometry
    {
        Float bottomRadius;
        Float topRadius;

        // The quadratics of its three surfaces for its test, one per lane (the side's cone, the bottom sphere, the top
        // sphere, the last lane unused): x^2 + z^2 + sign (slope y + offset)^2 = squared radius
        Float4 slopes;
        Float4 offsets;
        Float4 signs;
        Float4 squaredRadii;

        // The heights of the circles where the cone touches the spheres (x the bottom one, y the top one, z and w as
        // x and y): the side is the surface between them
        Float4 sideHeights;

        // The spheres' centers on the axis (x the bottom one, y the top one)
        Float4 centers;

        // Along the meridian, for the texture coordinates: the angle of the side's normal over the horizon (x), the
        // side's length (y), the whole way from the bottom to the top (z), one per the centers' distance (w)
        Float4 meridian;

        // A capsule of radius 0.5: two units long, one across
        RoundConeGeometry() noexcept;

        RoundConeGeometry(Float bottomRadius, Float topRadius) noexcept;
    };

    AxisAlignedBoundingBox bounding(const RoundConeGeometry& cone) noexcept;

    // The height (broadcast) of the center of the sphere that touches the surface in the point from inside: one of
    // those between the form's two spheres, whose hull it is
    Float4 centerAt(const RoundConeGeometry& cone, const Float4& point) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const RoundConeGeometry& cone, const Float4& point) noexcept;

    // The span of the ray's line (its direction of any length) in the solid: where it enters it (x) and leaves it (y),
    // x > y where it misses, whether behind its start or ahead, without culling or reach: the span a CSG operand has
    Float4 crossings(const Ray& ray, const RoundConeGeometry& cone) noexcept;

    // The distance along the ray (its direction of any length) to the round cone, as a sphere's test: the entry (a
    // front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a
    // ray starts on it itself (originId); the ray's maxDistance where it misses. The ray's span from the first entry to
    // the last exit of the two spheres and the truncated cone between them, which together fill the convex solid.
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const RoundConeGeometry& cone, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, from the nearer sphere
    // or from the side between them (https://iquilezles.org/articles/distfunctions/, round cone)
    [[nodiscard]] Float signedDistance(const RoundConeGeometry& cone, const Float4& point) noexcept;
}
