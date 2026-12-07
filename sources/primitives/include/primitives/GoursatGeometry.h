#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // Goursat's quartic surface x^4 + y^4 + z^4 + a (x^2 + y^2 + z^2) + b = 0 of a size that touches the box from -1 to
    // 1: the squares of the coordinates lie on a sphere around (h, h, h), (x^2 - h)^2 + (y^2 - h)^2 + (z^2 - h)^2 =
    // r^2. The hollowness h gives its shape: rounder below 0, the quartic sphere at 0, its faces caved in above that,
    // hollow from 1 / (1 + sqrt(3)) = 0.366 on, the cavity open through a hole in each face from 1 / (1 + sqrt(2)) =
    // 0.414 on (the tanglecube has 0.487), eight parts at the corners from 0.5 on. A closed solid that isn't convex: a
    // ray can enter and leave it twice.
    struct [[nodiscard]] GoursatGeometry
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
        GoursatGeometry() noexcept;

        explicit GoursatGeometry(Float hollowness) noexcept;
    };

    AxisAlignedBoundingBox bounding(const GoursatGeometry& goursat) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const GoursatGeometry& goursat, const Float4& point) noexcept;

    // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there are
    // none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, originId, else
    // 0): what its spans as a CSG operand follow from
    [[nodiscard]] Float8 crossings(
        const RayCast& rayCast, const GoursatGeometry& goursat, Size2::ValueType originId, Float& startOut
    ) noexcept;

    // The distance along the ray (its direction of any length) to the surface: the nearest entry (a front face) unless
    // front faces are culled or exit (a back face) unless those are, beyond the one where a ray starts on it itself
    // (originId); the ray's maxDistance where it misses
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const GoursatGeometry& goursat, Size2::ValueType originId) noexcept;

    // A signed distance bound of a point (its w ignored) from the surface, negative inside, 0 on it. Not exact, as the
    // quartic has no closed-form distance: the surface's function at the point (beyond the box from -1 to 1 at the
    // box's nearest point) per its greatest slope in the box, and at least the distance from the box. The surface is
    // at least this far away, next to it farther by what its slope there is less than the greatest.
    [[nodiscard]] Float signedDistance(const GoursatGeometry& goursat, const Float4& point) noexcept;
}
