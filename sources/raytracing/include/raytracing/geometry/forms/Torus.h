#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A torus around the y axis whose outer rim has the radius 1: a tube of the radius tubeRadius whose center runs
    // around the axis, primitives' TorusGeometry as a form. Its texture coordinates are toroidal: u around the axis as
    // on a cylinder, v around the tube from the inside over the bottom, the outside (0.5) and the top, both in [0, 1].
    struct Torus : Form
    {
        // Its tube and its test (primitives)
        TorusGeometry geometry;
        // A tube of radius 0.25
        Torus() noexcept;

        explicit Torus(Float tubeRadius) noexcept;

        ~Torus() override;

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
            return static_cast<Float>(217);
        }
    };
}
