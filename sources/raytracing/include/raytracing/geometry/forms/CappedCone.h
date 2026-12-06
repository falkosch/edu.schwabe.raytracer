#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A capped (truncated) cone around the y axis from y = -1 to y = 1: the radius bottomRadius at the bottom and
    // topRadius at the top, a disc cap at each end (a cylinder for equal radii, a cone with its apex at an end for a
    // radius 0). A closed convex solid: rays enter it through front faces and leave through back faces, as a sphere's.
    // Its texture coordinates are cylindrical on the side (u around the axis from -z towards +x, v up the axis) and as
    // the box's top and bottom faces on the caps.
    struct CappedCone : Form
    {
        // Where a ray meets it: the distance and the surface there (the side, the bottom or the top cap). The distance
        // is the ray's maxDistance where it misses, as the forms' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT surface;
        };

        static constexpr ASizeT Side = 0;
        static constexpr ASizeT Bottom = 1;
        static constexpr ASizeT Top = 2;

        // The outward unit normal at a point of the surface
        [[nodiscard]] Float4 normalAt(const Float4& point, ASizeT surface) const noexcept;

        Float bottomRadius;
        Float topRadius;

        // The side's radius along y as m + k y, for its test: (1, k, 1, 0), (1, -k, 1, 0) and (0, m, 0, 0)
        Float4 slopes;
        Float4 signedSlopes;
        Float4 offsets;

        // A cone of radius 1 at the bottom and 0 at the top
        CappedCone() noexcept;

        CappedCone(Float bottomRadius, Float topRadius) noexcept;

        ~CappedCone() override;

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
            return static_cast<Float>(46);
        }
    };

    // The nearest hit of the ray (its direction of any length) on the capped cone, as a sphere's test: the entry (a
    // front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a
    // ray starts on the cone itself (originId). The ray's span between the caps' planes and inside the side.
    [[nodiscard]] CappedCone::Hit
    cappedConeIntersection(const RayCast& rayCast, const CappedCone& cone, Size2::ValueType originId) noexcept;
}
