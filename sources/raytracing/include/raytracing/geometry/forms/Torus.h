#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A torus around the y axis whose outer rim has the radius 1: a tube of the radius tubeRadius, at most 0.5 (where
    // its hole closes), whose center runs around the axis. A closed solid that isn't convex: a ray can enter and leave
    // it twice. Its texture coordinates are toroidal: u around the axis as on a cylinder, v around the tube from the
    // inside over the bottom, the outside (0.5) and the top, both in [0, 1].
    struct Torus : Form
    {
        Float tubeRadius;

        // A tube of radius 0.25
        Torus() noexcept;

        explicit Torus(Float tubeRadius) noexcept;

        ~Torus() override;

        // The distance of the tube's center from the axis
        [[nodiscard]] Float majorRadius() const noexcept;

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
            return static_cast<Float>(217);
        }
    };

    // The distance along the ray (its direction of any length) to the torus: the nearest entry (a front face) unless
    // front faces are culled or exit (a back face) unless those are, beyond the one where a ray starts on it itself
    // (originId); the ray's maxDistance where it misses
    [[nodiscard]] Float
    torusIntersection(const RayCast& rayCast, const Torus& torus, Size2::ValueType originId) noexcept;
}
