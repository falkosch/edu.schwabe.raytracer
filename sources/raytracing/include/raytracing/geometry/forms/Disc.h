#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A disc of radius 1 around the origin in the plane y = 0 (a flat cap, a flat emitter: a spot light's opening),
    // primitives' DiscGeometry as a form: it shows from both sides. Its texture coordinates map it as the box's top
    // and bottom faces, u along x and v along -z seen from above, both in [0, 1].
    struct Disc : Form
    {
        // Its test (primitives)
        DiscGeometry geometry;

        Disc() noexcept;

        ~Disc() override;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(6.9);
        }
    };
}
