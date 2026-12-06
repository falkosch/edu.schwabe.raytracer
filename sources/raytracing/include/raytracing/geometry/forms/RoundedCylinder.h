#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A cylinder around the y axis from y = -1 to y = 1 whose rims are rounded by the radius rounding, at most its own
    // radius and 1 (a capsule where it is the cylinder's radius, a sphere where that is 1) and at least 0.001 (a sharp
    // cylinder in effect). What a ball of the rounding
    // covers whose center moves in the core, the smaller cylinder. A closed convex solid: rays enter it through front
    // faces and leave through back faces, as a sphere's. Its texture coordinates are the capped cone's: cylindrical on
    // the side, planar on the caps, a rim's those of the one its normal is nearer to.
    struct RoundedCylinder : Form
    {
        Float radius;
        Float rounding;

        // A cylinder of radius 1 with a rounding of 0.2
        RoundedCylinder() noexcept;

        RoundedCylinder(Float radius, Float rounding) noexcept;

        ~RoundedCylinder() override;

        // The outward unit normal at a point of the surface
        [[nodiscard]] Float4 normalAt(const Float4& point) const noexcept;

        AxisAlignedBoundingBox getBounding() const noexcept override;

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
            return static_cast<Float>(88);
        }
    };

    // The distance along the ray (its direction of any length) to the rounded cylinder, as a sphere's test: the entry
    // (a front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where
    // a ray starts on it itself (originId); the ray's maxDistance where it misses. The ray's span in the sharp
    // cylinder, and where that begins or ends at a rim, the way on to the rim's torus: the squared distance from the
    // core is convex along the ray, and a parabola that touches it finds the torus in a few steps.
    [[nodiscard]] Float roundedCylinderIntersection(
        const RayCast& rayCast, const RoundedCylinder& cylinder, Size2::ValueType originId
    ) noexcept;
}
