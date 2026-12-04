#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A disc of radius 1 around the origin in the plane y = 0 (a flat cap, a flat emitter: a spot light's opening). It
    // has no thickness and shows from both sides, as the limit of a flat cylinder: a ray that crosses it enters and
    // leaves it at once. Its hit is the face the ray comes from, a front face with the outward normal of that side (+y
    // above, -y below), unless only front faces are culled (a ray inside a transmissive object): then the face it
    // leaves through, a back face. Its texture coordinates map it as the box's top and bottom faces, u along x and v
    // along -z seen from above, both in [0, 1].
    struct Disc : Form
    {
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

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(6.9);
        }
    };

    // The distance along the ray (its direction of any length) to the unit disc in the plane y = 0: the ray's
    // maxDistance where it misses it (parallel, behind it, outside the radius, out of reach) and for a ray that starts
    // on the disc itself (originId), which can't meet it again
    [[nodiscard]] Float discIntersection(const RayCast& rayCast, Size2::ValueType originId) noexcept;
}
