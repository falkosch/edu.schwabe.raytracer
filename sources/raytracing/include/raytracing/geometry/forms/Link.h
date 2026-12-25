#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A chain's link: a tube of the radius tubeRadius that runs in the plane y = 0 around a stadium, two half circles
    // towards +x and -x joined by straight lines, primitives' LinkGeometry as a form. Its texture coordinates are
    // toroidal: u along the tube as around a Torus, v around it.
    struct Link : Form
    {
        // Its width, its tube and its test (primitives)
        LinkGeometry geometry;
        // Half as wide as long, with a tube of radius 0.15
        Link() noexcept;

        Link(Float halfWidth, Float tubeRadius) noexcept;

        ~Link() override;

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
            return static_cast<Float>(310);
        }
    };
}
