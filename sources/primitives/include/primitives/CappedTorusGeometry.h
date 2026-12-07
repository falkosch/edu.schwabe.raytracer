#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A part of a torus around the y axis, as a TorusGeometry of the same tube radius, with spherical ends: its tube
    // runs halfAngle (up to pi, where it closes) to both sides of the direction -z. A closed solid that isn't convex.
    struct [[nodiscard]] CappedTorusGeometry
    {
        Float tubeRadius;
        Float halfAngle;

        // The sine and cosine of the half angle: where its ends lie, at (+-sine, 0, -cosine) times the major radius
        Float endSine;
        Float endCosine;

        // Three quarters of a torus with a tube of radius 0.25
        CappedTorusGeometry() noexcept;

        CappedTorusGeometry(Float tubeRadius, Float halfAngle) noexcept;

        // The distance of the tube's center from the axis
        [[nodiscard]] Float majorRadius() const noexcept;
    };

    AxisAlignedBoundingBox bounding(const CappedTorusGeometry& torus) noexcept;

    // The unit direction from the axis to the tube's center that is nearest to a point
    Float4 outwardsAt(const CappedTorusGeometry& torus, const Float4& point) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const CappedTorusGeometry& torus, const Float4& point) noexcept;

    // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there are
    // none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, originId, else
    // 0): what its spans as a CSG operand follow from
    [[nodiscard]] Float8 crossings(
        const RayCast& rayCast, const CappedTorusGeometry& torus, Size2::ValueType originId, Float& startOut
    ) noexcept;

    // The distance along the ray (its direction of any length) to the capped torus, as a torus' test: its crossings of
    // the whole torus between the ends and of the spheres at the ends beyond those
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const CappedTorusGeometry& torus, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, from the arc between
    // the ends or the nearer end, less the tube's radius (https://iquilezles.org/articles/distfunctions/, capped torus)
    [[nodiscard]] Float signedDistance(const CappedTorusGeometry& torus, const Float4& point) noexcept;
}
