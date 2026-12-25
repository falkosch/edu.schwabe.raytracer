#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A round cone around the y axis from y = -1 to y = 1: a sphere of the radius bottomRadius at the bottom, one of
    // topRadius at the top, and the cone tangent to both between them (a capsule for equal radii), primitives'
    // RoundConeGeometry as a form. Its texture coordinates are cylindrical: u around the axis as on a cylinder, v the
    // way along the surface from the bottom to the top, both in [0, 1].
    struct RoundCone : Form
    {
        // Its radii and its test (primitives)
        RoundConeGeometry geometry;

        // A capsule of radius 0.5: two units long, one across
        RoundCone() noexcept;

        RoundCone(Float bottomRadius, Float topRadius) noexcept;

        ~RoundCone() override;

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
            return static_cast<Float>(54);
        }
    };
}
