#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A capped (truncated) cone around the y axis from y = -1 to y = 1: the radius bottomRadius at the bottom and
    // topRadius at the top, a disc cap at each end (a cylinder for equal radii, a cone with its apex at an end for a
    // radius 0), primitives' CappedConeGeometry as a form.
    // Its texture coordinates are cylindrical on the side (u around the axis from -z towards +x, v up the axis) and as
    // the box's top and bottom faces on the caps.
    struct CappedCone : Form
    {
        using Hit = CappedConeGeometry::Hit;

        static constexpr ASizeT Side = CappedConeGeometry::Side;
        static constexpr ASizeT Bottom = CappedConeGeometry::Bottom;
        static constexpr ASizeT Top = CappedConeGeometry::Top;

        // Its radii and its test (primitives)
        CappedConeGeometry geometry;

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

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(46);
        }
    };
}
