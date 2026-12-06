#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Goursat's quartic surface x^4 + y^4 + z^4 + a (x^2 + y^2 + z^2) + b = 0 of a size that touches the box from -1 to
    // 1: the squares of the coordinates lie on a sphere around (h, h, h), (x^2 - h)^2 + (y^2 - h)^2 + (z^2 - h)^2 =
    // r^2. The hollowness h gives its shape: rounder below 0, the quartic sphere at 0, its faces caved in above that,
    // hollow from 1 / (1 + sqrt(3)) = 0.366 on, the cavity open through a hole in each face from 1 / (1 + sqrt(2)) =
    // 0.414 on (the tanglecube has 0.487), eight parts at the corners from 0.5 on. A closed solid that isn't convex: a
    // ray can enter and leave it twice. Its texture coordinates are the box's, per face (BoxTextureMapping::PerFace),
    // of the face whose axis is nearest to the normal.
    struct Goursat : Form
    {
        inline static const auto MinHollowness = NegativeOne<Float>();
        static constexpr auto MaxHollowness = static_cast<Float>(0.9);

        Float hollowness;

        // of the sphere the squares lie on, and of the sphere around the solid
        Float squaredRadius;
        Float squaredOuterRadius;

        // half its thickness in a corner, at most 0.5
        Float halfThickness;

        // A frame with holes, of the hollowness 0.45
        Goursat() noexcept;

        explicit Goursat(Float hollowness) noexcept;

        ~Goursat() override;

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
            return static_cast<Float>(242);
        }
    };

    // The distance along the ray (its direction of any length) to the surface: the nearest entry (a front face) unless
    // front faces are culled or exit (a back face) unless those are, beyond the one where a ray starts on it itself
    // (originId); the ray's maxDistance where it misses
    [[nodiscard]] Float
    goursatIntersection(const RayCast& rayCast, const Goursat& goursat, Size2::ValueType originId) noexcept;
}
