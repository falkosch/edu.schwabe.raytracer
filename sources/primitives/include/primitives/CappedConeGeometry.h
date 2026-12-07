#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A capped (truncated) cone around the y axis from y = -1 to y = 1: the radius bottomRadius at the bottom and
    // topRadius at the top, a disc cap at each end (a cylinder for equal radii, a cone with its apex at an end for a
    // radius 0). A closed convex solid: rays enter it through front faces and leave through back faces, as a sphere's.
    struct [[nodiscard]] CappedConeGeometry
    {
        // Where a ray meets it: the distance and the surface there (the side, the bottom or the top cap). The distance
        // is the ray's maxDistance where it misses, as the shapes' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT surface;
        };

        // The span of a ray's line in it (the distances where it enters, x, and leaves, y; x > y where it misses) and
        // the surfaces there
        struct Span
        {
            Float4 span;
            ASizeT entrySurface;
            ASizeT exitSurface;
        };

        static constexpr ASizeT Side = 0;
        static constexpr ASizeT Bottom = 1;
        static constexpr ASizeT Top = 2;

        Float bottomRadius;
        Float topRadius;

        // The side's radius along y as m + k y, for its test: (1, k, 1, 0), (1, -k, 1, 0) and (0, m, 0, 0)
        Float4 slopes;
        Float4 signedSlopes;
        Float4 offsets;

        // A cone of radius 1 at the bottom and 0 at the top
        CappedConeGeometry() noexcept;

        CappedConeGeometry(Float bottomRadius, Float topRadius) noexcept;
    };

    AxisAlignedBoundingBox bounding(const CappedConeGeometry& cone) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const CappedConeGeometry& cone, const Float4& point, ASizeT surface) noexcept;

    // The span of the ray's line (its direction of any length) between the caps' planes and inside the side, whether
    // behind its start or ahead, without culling or reach: the span a CSG operand has
    CappedConeGeometry::Span crossings(const Ray& ray, const CappedConeGeometry& cone) noexcept;

    // The nearest hit of the ray (its direction of any length) on the capped cone, as a sphere's test: the entry (a
    // front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a
    // ray starts on the cone itself (originId).
    [[nodiscard]] CappedConeGeometry::Hit
    nearestIntersection(const RayCast& rayCast, const CappedConeGeometry& cone, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, from the nearer cap or
    // from the side's line in the meridian plane (https://iquilezles.org/articles/distfunctions/, capped cone)
    [[nodiscard]] Float signedDistance(const CappedConeGeometry& cone, const Float4& point) noexcept;
}
