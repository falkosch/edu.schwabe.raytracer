#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A truncated pyramid around the y axis from y = -1 to y = 1: a rectangle at each end, centered on the axis with
    // its sides along x and z, of the half sizes bottomHalfSize (x along x, y along z) at the bottom and topHalfSize at
    // the top (a box for equal sizes, a pyramid or a wedge for sizes 0 at an end). A convex polyhedron of 6 planes: the
    // caps and four trapezoids. Rays enter it through front faces and leave through back faces, as a box's.
    struct [[nodiscard]] TruncatedPyramidGeometry
    {
        static constexpr ASizeT PlaneCount = 6;

        // Where a ray meets it: the distance and the plane of the face there (an index into the planes). The distance
        // is the ray's maxDistance where it misses, as the shapes' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT plane;
        };

        // The span of a ray's line in it (the distances where it enters, x, and leaves, y; x > y where it misses) and
        // the planes of the faces there
        struct Span
        {
            Float4 span;
            ASizeT entryPlane;
            ASizeT exitPlane;
        };

        Float2 bottomHalfSize;
        Float2 topHalfSize;

        // The planes of its faces, their outward unit normals and their distances from the origin (w): the inside is
        // where n . p <= w. The top (+y), the bottom (-y), then the sides towards +x, -x, +z and -z.
        Float4 planes[PlaneCount];

        // The same planes one per SIMD lane, for the test; the lanes past them hold no plane (a zero normal at the
        // distance 1, which every point is inside of)
        Float3x8 laneNormals;
        Float8 laneDistances;

        // A box from -1 to 1
        TruncatedPyramidGeometry() noexcept;

        TruncatedPyramidGeometry(const Float2& bottomHalfSize, const Float2& topHalfSize) noexcept;
    };

    AxisAlignedBoundingBox bounding(const TruncatedPyramidGeometry& pyramid) noexcept;

    // The span of the ray's line (its direction of any length) in the pyramid, whether behind its start or ahead (none
    // where it ends behind it), without culling or reach: the span a CSG operand has
    TruncatedPyramidGeometry::Span crossings(const Ray& ray, const TruncatedPyramidGeometry& pyramid) noexcept;

    // The nearest hit of the ray (its direction of any length) on the convex polyhedron of up to 8 planes, one per lane
    // (their outward unit normals and distances from the origin; a lane of a zero normal at a positive distance holds
    // none), by Haines 1991: the ray clipped by each plane's half-space, all planes at once. As a box's test: the entry
    // (a front face) unless front faces are culled or the ray starts on the polyhedron itself (originId), else the exit
    // (a back face) unless back faces are culled.
    [[nodiscard]] TruncatedPyramidGeometry::Hit convexPolyhedronIntersection(
        const RayCast& rayCast, const Float3x8& normals, const Float8& distances, Size2::ValueType originId
    ) noexcept;

    // The nearest hit of the ray on the truncated pyramid, the convex polyhedron of its planes
    [[nodiscard]] TruncatedPyramidGeometry::Hit nearestIntersection(
        const RayCast& rayCast, const TruncatedPyramidGeometry& pyramid, Size2::ValueType originId
    ) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: the largest of the distances
    // from the faces' planes. Exact inside and beside a face; beyond an edge or a corner a lower bound (the edge or
    // corner is farther away than each of its planes), 0 only on the surface.
    [[nodiscard]] Float signedDistance(const TruncatedPyramidGeometry& pyramid, const Float4& point) noexcept;
}
