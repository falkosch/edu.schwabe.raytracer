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
        // Where a ray meets it: the distance and the surface there, the lane of its test's candidate (below Bottom the
        // side, then the bottom and the top cap). The distance is the ray's maxDistance where it misses, as the forms'
        // tests have it.
        struct Hit
        {
            Float distance;
            ASizeT surface;
        };

        static constexpr ASizeT Bottom = 2;
        static constexpr ASizeT Top = 3;

        // The outward unit normal at a point of the surface
        Float4 normalAt(const Float4& point, ASizeT surface) const noexcept;

        Float bottomRadius;
        Float topRadius;

        // A cone of radius 1 at the bottom and 0 at the top
        CappedCone();

        CappedCone(Float bottomRadius, Float topRadius);

        ~CappedCone() override;

        AxisAlignedBoundingBox getBounding() const override;

        ASizeT getFaceCount() const override;

        Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const override;

        Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const override;

        Float getIndividualIntersectionCosts() const override
        {
            return 53.f;
        }
    };

    // The nearest hit of the ray (its direction of any length) on the capped cone of the radii (y from -1 to 1), as a
    // sphere's test: front faces (where the ray enters the solid) unless they are culled, back faces (where it leaves
    // it) unless those are, and no hit within the epsilon of its start for a ray that starts on the cone itself
    // (originId)
    CappedCone::Hit cappedConeIntersection(
        const RayCast& rayCast, Float bottomRadius, Float topRadius, Size2::ValueType originId
    ) noexcept;
}
