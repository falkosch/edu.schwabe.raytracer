#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A truncated pyramid around the y axis from y = -1 to y = 1: a rectangle at each end, centered on the axis with
    // its sides along x and z, of the half sizes bottomHalfSize (x along x, y along z) at the bottom and topHalfSize at
    // the top (a box for equal sizes, a pyramid or a wedge for sizes 0 at an end). A convex polyhedron of 6 planes: the
    // caps and four trapezoids. Rays enter it through front faces and leave through back faces, as a box's. Its texture
    // coordinates are a box's per face, from its corners projected along the face's axis.
    struct TruncatedPyramid : Form
    {
        static constexpr ASizeT PlaneCount = 6;

        // Where a ray meets it: the distance and the plane of the face there (an index into the planes). The distance
        // is the ray's maxDistance where it misses, as the forms' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT plane;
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
        TruncatedPyramid() noexcept;

        TruncatedPyramid(const Float2& bottomHalfSize, const Float2& topHalfSize) noexcept;

        ~TruncatedPyramid() override;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        void spanIntersection(
            const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(27);
        }
    };

    // The nearest hit of the ray (its direction of any length) on the convex polyhedron of up to 8 planes, one per lane
    // (their outward unit normals and distances from the origin; a lane of a zero normal at a positive distance holds
    // none), by Haines 1991: the ray clipped by each plane's half-space, all planes at once. As a box's test: the entry
    // (a front face) unless front faces are culled or the ray starts on the polyhedron itself (originId), else the exit
    // (a back face) unless back faces are culled.
    [[nodiscard]] TruncatedPyramid::Hit convexPolyhedronIntersection(
        const RayCast& rayCast, const Float3x8& normals, const Float8& distances, Size2::ValueType originId
    ) noexcept;
}
