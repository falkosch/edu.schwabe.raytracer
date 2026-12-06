#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A chain's link: a tube of the radius tubeRadius that runs in the plane y = 0 around a stadium, two half circles
    // towards +x and -x joined by straight lines. It reaches from x = -1 to x = 1 and from z = -halfWidth to z =
    // halfWidth (at most 1, where it is a torus), the tube at most half as thick as that, where its hole closes. A
    // closed solid that isn't convex. Its texture coordinates are toroidal: u along the tube as around a Torus, v
    // around it.
    struct Link : Form
    {
        Float halfWidth;
        Float tubeRadius;

        // Half as wide as long, with a tube of radius 0.15
        Link() noexcept;

        Link(Float halfWidth, Float tubeRadius) noexcept;

        ~Link() override;

        // The radius of the half circles around which the tube's center runs
        [[nodiscard]] Float majorRadius() const noexcept;

        // Half the length of the straight parts: the half circles' centers lie at x = +-halfLength
        [[nodiscard]] Float halfLength() const noexcept;

        // The unit direction to the tube's center that is nearest to a point, from the center of its half circle or
        // across the straight parts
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
            return static_cast<Float>(310);
        }
    };

    // The distance along the ray (its direction of any length) to the link, as a torus' test: its crossings of the two
    // tori beyond the straight parts' ends and of the two cylinders between those
    [[nodiscard]] Float linkIntersection(const RayCast& rayCast, const Link& link, Size2::ValueType originId) noexcept;
}
