#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A part of a torus around the y axis, as a Torus of the same tube radius, with spherical ends: its tube runs
    // halfAngle (up to pi, where it closes) to both sides of the direction -z. A closed solid that isn't convex. Its
    // texture coordinates are toroidal: u along the tube from its end towards -x to the one towards +x, v around it as
    // on a Torus.
    struct CappedTorus : Form
    {
        Float tubeRadius;
        Float halfAngle;

        // The sine and cosine of the half angle: where its ends lie, at (+-sine, 0, -cosine) times the major radius
        Float endSine;
        Float endCosine;

        // Three quarters of a torus with a tube of radius 0.25
        CappedTorus() noexcept;

        CappedTorus(Float tubeRadius, Float halfAngle) noexcept;

        ~CappedTorus() override;

        // The distance of the tube's center from the axis
        [[nodiscard]] Float majorRadius() const noexcept;

        // The unit direction from the axis to the tube's center that is nearest to a point
        [[nodiscard]] Float4 outwardsAt(const Float4& point) const noexcept;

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
            return static_cast<Float>(248);
        }
    };

    // The distance along the ray (its direction of any length) to the capped torus, as a torus' test: its crossings of
    // the whole torus between the ends and of the spheres at the ends beyond those
    [[nodiscard]] Float
    cappedTorusIntersection(const RayCast& rayCast, const CappedTorus& torus, Size2::ValueType originId) noexcept;
}
