#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A cylinder around the y axis from y = -1 to y = 1 whose rims are rounded by the radius rounding, primitives'
    // RoundedCylinderGeometry as a form. Its texture coordinates are the capped cone's: cylindrical on the side, planar
    // on the caps, a rim's those of the one its normal is nearer to.
    struct RoundedCylinder : Form
    {
        // Its radius, its rounding and its test (primitives)
        RoundedCylinderGeometry geometry;
        // A cylinder of radius 1 with a rounding of 0.2
        RoundedCylinder() noexcept;

        RoundedCylinder(Float radius, Float rounding) noexcept;

        ~RoundedCylinder() override;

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

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(88);
        }
    };
}
