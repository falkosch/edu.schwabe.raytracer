#include "primitives/TorusGeometry.h"
#include "../stdafx.h"

#include "primitives/closest_approach.h"
#include "primitives/torus_crossings.h"
#include "primitives/tube_crossing.h"

#include <cassert>

namespace primitives
{
    namespace
    {
        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    TorusGeometry::TorusGeometry() noexcept : TorusGeometry(static_cast<Float>(0.25))
    {
    }

    TorusGeometry::TorusGeometry(const Float tubeRadiusIn) noexcept : tubeRadius(min(tubeRadiusIn, Half<Float>()))
    {
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>());
    }

    Float TorusGeometry::majorRadius() const noexcept
    {
        return One<Float>() - tubeRadius;
    }

    AxisAlignedBoundingBox bounding(const TorusGeometry& torus) noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), -torus.tubeRadius, NegativeOne<Float>(), One<Float>()),
            Float4(One<Float>(), torus.tubeRadius, One<Float>(), One<Float>())
        );
    }

    Float8 crossings(
        const RayCast& rayCast, const TorusGeometry& torus, const Size2::ValueType originId, Float& startOut
    ) noexcept
    {
        startOut = Zero<Float>();
        // per unit, from where the ray comes nearest to the center
        const auto perLength = rlength3v(rayCast.ray.direction);
        const auto direction = rayCast.ray.direction * perLength;
        const auto shift = closestApproach(rayCast.ray);
        const auto nearestPoint = point(rayCast.ray, shift);
        const auto crossings = multiplyAdd(
            torusCrossings(nearestPoint, direction, Float4(torus.majorRadius()), Float4(torus.tubeRadius)),
            perLength, shift
        );
        const auto lanes = Float8(crossings, Infinity<Float4>());
        if (selfOcclusion(rayCast, originId))
        {
            const auto leaving = dot3(normalAt(torus, rayCast.ray.origin), direction) > Zero<Float>();
            startOut = ownTubeCrossing(lanes, leaving, torus.tubeRadius * x(perLength));
        }
        return lanes;
    }

    Float
    nearestIntersection(const RayCast& rayCast, const TorusGeometry& torus, const Size2::ValueType originId) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = crossings(rayCast, torus, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 normalAt(const TorusGeometry& torus, const Float4& point) noexcept
    {
        // away from the tube's center, which lies across the axis
        const auto across = point * Across;
        const auto fromAxis = length3v(across);
        return normalize3(zeroW(point) - across * (Float4(torus.majorRadius()) / (fromAxis + Nudge)));
    }

    Float signedDistance(const TorusGeometry& torus, const Float4& point) noexcept
    {
        // from the tube's center line: across the axis from its circle, along the axis from its plane
        const auto fromCircle = length3v(point * Across) - Float4(torus.majorRadius());
        const auto height = yyyy(point);
        return x(sqrt(multiplyAdd(fromCircle, fromCircle, height * height))) - torus.tubeRadius;
    }
}
