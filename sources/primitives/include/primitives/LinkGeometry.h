#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A chain's link: a tube of the radius tubeRadius that runs in the plane y = 0 around a stadium, two half circles
    // towards +x and -x joined by straight lines. It reaches from x = -1 to x = 1 and from z = -halfWidth to z =
    // halfWidth (at most 1, where it is a torus), the tube at most half as thick as that, where its hole closes. A
    // closed solid that isn't convex.
    struct [[nodiscard]] LinkGeometry
    {
        Float halfWidth;
        Float tubeRadius;

        // Half as wide as long, with a tube of radius 0.15
        LinkGeometry() noexcept;

        LinkGeometry(Float halfWidth, Float tubeRadius) noexcept;

        // The radius of the half circles around which the tube's center runs
        [[nodiscard]] Float majorRadius() const noexcept;

        // Half the length of the straight parts: the half circles' centers lie at x = +-halfLength
        [[nodiscard]] Float halfLength() const noexcept;
    };

    AxisAlignedBoundingBox bounding(const LinkGeometry& link) noexcept;

    // The unit direction to the tube's center that is nearest to a point, from the center of its half circle or
    // across the straight parts
    Float4 outwardsAt(const LinkGeometry& link, const Float4& point) noexcept;

    // The outward unit normal at a point of the surface
    Float4 normalAt(const LinkGeometry& link, const Float4& point) noexcept;

    // The crossings of the ray's line with the solid, in two sets of lanes (as tube_crossing.h has them, positive
    // infinity where there are none; both stay as they are where the line misses the sphere around the link), and
    // where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, originId, else 0): what its
    // spans as a CSG operand follow from
    void crossings(
        const RayCast& rayCast, const LinkGeometry& link, Size2::ValueType originId, Float8& torusLanesOut,
        Float8& lineLanesOut, Float& startOut
    ) noexcept;

    // The distance along the ray (its direction of any length) to the link, as a torus' test: its crossings of the two
    // tori beyond the straight parts' ends and of the two cylinders between those
    [[nodiscard]] Float
    nearestIntersection(const RayCast& rayCast, const LinkGeometry& link, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside: exact, from the stadium less
    // the tube's radius (https://iquilezles.org/articles/distfunctions/, link)
    [[nodiscard]] Float signedDistance(const LinkGeometry& link, const Float4& point) noexcept;
}
