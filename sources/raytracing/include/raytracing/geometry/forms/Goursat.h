#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Goursat's quartic surface x^4 + y^4 + z^4 + a (x^2 + y^2 + z^2) + b = 0 of a size that touches the box from -1 to
    // 1, its shape by its hollowness, primitives' GoursatGeometry as a form. Its texture coordinates are the box's, per
    // face (BoxTextureMapping::PerFace), of the face whose axis is nearest to the normal.
    struct Goursat : Form
    {
        inline static const auto MinHollowness = GoursatGeometry::MinHollowness;
        static constexpr auto MaxHollowness = GoursatGeometry::MaxHollowness;

        // Its hollowness and its test (primitives)
        GoursatGeometry geometry;
        // A frame with holes, of the hollowness 0.45
        Goursat() noexcept;

        explicit Goursat(Float hollowness) noexcept;

        ~Goursat() override;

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
            return static_cast<Float>(242);
        }
    };
}
