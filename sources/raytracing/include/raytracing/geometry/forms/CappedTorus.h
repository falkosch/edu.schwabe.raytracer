#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A part of a torus around the y axis, as a Torus of the same tube radius, with spherical ends, primitives'
    // CappedTorusGeometry as a form. Its texture coordinates are toroidal: u along the tube from its end towards -x to
    // the one towards +x, v around it as on a Torus.
    struct CappedTorus : Form
    {
        // Its tube, its ends and its test (primitives)
        CappedTorusGeometry geometry;
        // Three quarters of a torus with a tube of radius 0.25
        CappedTorus() noexcept;

        CappedTorus(Float tubeRadius, Float halfAngle) noexcept;

        ~CappedTorus() override;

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
            return static_cast<Float>(248);
        }
    };
}
