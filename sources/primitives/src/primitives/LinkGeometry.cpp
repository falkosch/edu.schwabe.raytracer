#include "primitives/LinkGeometry.h"
#include "../stdafx.h"

#include "primitives/closest_approach.h"
#include "primitives/torus_crossings.h"
#include "primitives/tube_crossing.h"

#include <cassert>

namespace primitives
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};

        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // Per half circle its direction, and per crossing of the straight parts theirs across
        const Float8 HalfCircles{One<Float4>(), NegativeOne<Float4>()};
        const Float4 Lines{One<Float>(), One<Float>(), NegativeOne<Float>(), NegativeOne<Float>()};

        // How far the parts overlap, so that rounding doesn't leave a gap between them, where they are the same within
        // a square of it
        constexpr auto Overlap = static_cast<Float>(1e-5);
    }

    LinkGeometry::LinkGeometry() noexcept : LinkGeometry(Half<Float>(), static_cast<Float>(0.15))
    {
    }

    LinkGeometry::LinkGeometry(const Float halfWidthIn, const Float tubeRadiusIn) noexcept
        : halfWidth(min(halfWidthIn, One<Float>())), tubeRadius(min(tubeRadiusIn, Half<Float>() * halfWidth))
    {
        assert(halfWidthIn > Zero<Float>() && halfWidthIn <= One<Float>());
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>() * halfWidthIn);
    }

    Float LinkGeometry::majorRadius() const noexcept
    {
        return halfWidth - tubeRadius;
    }

    Float LinkGeometry::halfLength() const noexcept
    {
        return One<Float>() - halfWidth;
    }

    AxisAlignedBoundingBox bounding(const LinkGeometry& link) noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), -link.tubeRadius, -link.halfWidth, One<Float>()),
            Float4(One<Float>(), link.tubeRadius, link.halfWidth, One<Float>())
        );
    }

    void crossings(
        const RayCast& rayCast, const LinkGeometry& link, const Size2::ValueType originId, Float8& torusLanesOut,
        Float8& lineLanesOut, Float& startOut
    ) noexcept
    {
        startOut = Zero<Float>();
        // per unit, from where the ray comes nearest to the center
        const auto perLength = rlength3v(rayCast.ray.direction);
        const auto direction = rayCast.ray.direction * perLength;
        const auto shift = closestApproach(rayCast.ray);
        const auto nearestPoint = point(rayCast.ray, shift);
        if (x(dot3v(nearestPoint, nearestPoint)) >= One<Float>())
        {
            return;
        }
        const auto majorRadius = Float4(link.majorRadius());
        const auto tubeRadius = Float4(link.tubeRadius);
        const auto halfLength = Float4(link.halfLength());

        // the tori around the half circles' centers, from where the ray comes nearest to them, seen beyond their
        // planes
        const auto center = blend<true, false, false, false>(Zero<Float4>(), halfLength);
        const auto toCenter = xxxx(direction) * halfLength;
        const auto nearestPointPlus = multiplyAdd(direction, toCenter, nearestPoint - center);
        const auto nearestPointMinus = negativeMultiplyAdd(direction, toCenter, nearestPoint + center);
        const Float8 torusDistances(
            torusCrossings(nearestPointPlus, direction, majorRadius, tubeRadius) + toCenter,
            torusCrossings(nearestPointMinus, direction, majorRadius, tubeRadius) - toCenter
        );
        const auto torusX = multiplyAdd(Float8(xxxx(direction)), torusDistances, Float8(xxxx(nearestPoint)));
        const auto onHalfCircles = torusX * HalfCircles >= Float8(link.halfLength() - Overlap);

        // The straight parts, the cylinders along x at z = +-majorRadius: their quadratics a t^2 + 2 b t + c, seen
        // between the planes; the least nudge off 0 takes the crossings of a ray along them far away
        const auto directionAlong = blend<true, false, false, false>(direction, Zero<Float4>());
        const auto a = dot3v(directionAlong, directionAlong) + Nudge;
        const auto offsetZ = negativeMultiplyAdd(majorRadius, Lines, zzzz(nearestPoint));
        const auto offsetY = yyyy(nearestPoint);
        const auto b = multiplyAdd(yyyy(direction), offsetY, zzzz(direction) * offsetZ);
        const auto c = multiplyAdd(
            offsetY, offsetY, multiplySub(offsetZ, offsetZ, tubeRadius * tubeRadius)
        );
        const auto discriminants = multiplySub(b, b, a * c);
        const auto q = b + (sqrt(max(discriminants, Zero<Float4>())) | (b & SignBit));
        const auto first = q / a ^ SignBit;
        const auto second = c / (q + Nudge) ^ SignBit;
        const auto lineDistances = blend<false, true, false, true>(min(first, second), max(first, second));
        const auto lineX = multiplyAdd(xxxx(direction), lineDistances, xxxx(nearestPoint));
        const auto onLines = andnot(
            discriminants <= Zero<Float4>(), abs(lineX) <= halfLength + Float4(Overlap)
        );

        const auto scale = Float8(perLength);
        const auto offset = Float8(shift);
        const auto torusLanes =
            blendMasked(Infinity<Float8>(), multiplyAdd(torusDistances, scale, offset), onHalfCircles);
        const Float8 lineLanes(
            blendMasked(Infinity<Float4>(), multiplyAdd(lineDistances, perLength, shift), onLines),
            Infinity<Float4>()
        );
        torusLanesOut = torusLanes;
        lineLanesOut = lineLanes;
        if (selfOcclusion(rayCast, originId))
        {
            const auto leaving = dot3(normalAt(link, rayCast.ray.origin), direction) > Zero<Float>();
            const auto radius = link.tubeRadius * x(perLength);
            startOut =
                max(ownTubeCrossing(torusLanes, leaving, radius), ownTubeCrossing(lineLanes, leaving, radius));
        }
    }

    Float
    nearestIntersection(const RayCast& rayCast, const LinkGeometry& link, const Size2::ValueType originId) noexcept
    {
        auto torusLanes = Infinity<Float8>();
        auto lineLanes = Infinity<Float8>();
        auto start = Zero<Float>();
        crossings(rayCast, link, originId, torusLanes, lineLanes, start);
        return tubeDistance(
            rayCast,
            min(nearestTubeCrossing(rayCast, torusLanes, start), nearestTubeCrossing(rayCast, lineLanes, start))
        );
    }

    Float4 outwardsAt(const LinkGeometry& link, const Float4& point) noexcept
    {
        const auto across = point * Across;
        const auto length = Float4(link.halfLength());
        const auto center = blend<true, false, false, false>(Zero<Float4>(), clamp(across, length ^ SignBit, length));
        const auto fromCenter = across - center;
        return fromCenter / (length3v(fromCenter) + Nudge);
    }

    Float4 normalAt(const LinkGeometry& link, const Float4& point) noexcept
    {
        const auto length = Float4(link.halfLength());
        const auto position = zeroW(point);
        const auto center = blend<true, false, false, false>(Zero<Float4>(), clamp(position, length ^ SignBit, length));
        return normalize3(position - center - outwardsAt(link, point) * Float4(link.majorRadius()));
    }

    Float signedDistance(const LinkGeometry& link, const Float4& point) noexcept
    {
        // From the tube's center line, the stadium: across from the half circle whose center is the nearest point of
        // the line between the two centers, along y from its plane
        const auto across = point * Across;
        const auto beyondCenters = max(abs(across) - Float4(link.halfLength()), Zero<Float4>());
        const auto fromCenter = blend<true, false, false, false>(across, beyondCenters);
        const auto fromCircle = length3v(fromCenter) - Float4(link.majorRadius());
        const auto height = yyyy(point);
        return x(sqrt(multiplyAdd(fromCircle, fromCircle, height * height))) - link.tubeRadius;
    }
}
