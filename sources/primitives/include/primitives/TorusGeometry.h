#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A torus around the y axis whose outer rim has the radius 1: a tube of the radius tubeRadius, at most 0.5 (where
    // its hole closes), whose center runs around the axis. A closed solid that isn't convex: a ray can enter and leave
    // it twice.
    struct [[nodiscard]] TorusGeometry
    {
        Float tubeRadius;

        // A tube of radius 0.25
        TorusGeometry() noexcept;

        explicit TorusGeometry(Float tubeRadius) noexcept;

        // The distance of the tube's center from the axis
        [[nodiscard]] Float majorRadius() const noexcept;
    };

    AxisAlignedBoundingBox bounding(const TorusGeometry& torus) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const TorusGeometry& torus, const Float4& point) noexcept;

    // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there are
    // none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, originId, else
    // 0): what its spans as a CSG operand follow from
    [[nodiscard]] Float8
    crossings(const RayCast& rayCast, const TorusGeometry& torus, Size2::ValueType originId, Float& startOut) noexcept;

    // The distance along the ray (its direction of any length) to the torus: the nearest entry (a front face) unless
    // front faces are culled or exit (a back face) unless those are, beyond the one where a ray starts on it itself
    // (originId); the ray's maxDistance where it misses
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const TorusGeometry& torus, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, from the tube's center
    // line less the tube's radius (https://iquilezles.org/articles/distfunctions/, torus)
    [[nodiscard]] Float signedDistance(const TorusGeometry& torus, const Float4& point) noexcept;
}
