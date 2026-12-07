#include "primitives/CappedTorusGeometry.h"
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

        // Per pair of crossings: the entry and the exit
        const Float4 Sides{NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()};

        // Per crossing: of the torus 1, of the ends' spheres -1, and which end's, the one towards +x 1 or -x -1
        const Float8 Parts{One<Float4>(), NegativeOne<Float4>()};
        const Float4 Ends{One<Float>(), One<Float>(), NegativeOne<Float>(), NegativeOne<Float>()};
        const Float8 EndLanes{Zero<Float4>(), Ends};

        // How far the parts overlap, so that rounding doesn't leave a gap between them, where they are the same within
        // a square of it
        const Float8 Overlap{static_cast<Float>(-1e-5)};
    }

    CappedTorusGeometry::CappedTorusGeometry() noexcept
        : CappedTorusGeometry(static_cast<Float>(0.25), static_cast<Float>(0.75) * Pi<Float>())
    {
    }

    CappedTorusGeometry::CappedTorusGeometry(const Float tubeRadiusIn, const Float halfAngleIn) noexcept
        : tubeRadius(min(tubeRadiusIn, Half<Float>())), halfAngle(min(halfAngleIn, Pi<Float>())),
          endSine(max(vectorization::sin(halfAngle), Zero<Float>())), endCosine(vectorization::cos(halfAngle))
    {
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>());
        assert(halfAngleIn >= Zero<Float>());
    }

    Float CappedTorusGeometry::majorRadius() const noexcept
    {
        return One<Float>() - tubeRadius;
    }

    AxisAlignedBoundingBox bounding(const CappedTorusGeometry& torus) noexcept
    {
        const auto width =
            torus.endCosine <= Zero<Float>() ? One<Float>() : torus.majorRadius() * torus.endSine + torus.tubeRadius;
        const auto end = torus.tubeRadius - torus.majorRadius() * torus.endCosine;
        return AxisAlignedBoundingBox(
            Float4(-width, -torus.tubeRadius, NegativeOne<Float>(), One<Float>()),
            Float4(width, torus.tubeRadius, end, One<Float>())
        );
    }

    Float8 crossings(
        const RayCast& rayCast, const CappedTorusGeometry& torus, const Size2::ValueType originId, Float& startOut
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
            return Infinity<Float8>();
        }
        const auto majorRadius = Float4(torus.majorRadius());
        const auto tubeRadius = Float4(torus.tubeRadius);
        const auto torusLanes = torusCrossings(nearestPoint, direction, majorRadius, tubeRadius);

        // the spheres at the ends: where the ray comes nearest to their centers, and half its way through them
        const auto endX = majorRadius * Float4(torus.endSine) * Ends;
        const auto endZ = majorRadius * Float4(torus.endCosine) ^ SignBit;
        const auto middles = multiplyAdd(xxxx(direction), endX, zzzz(direction) * endZ);
        const auto offsetX = multiplyAdd(xxxx(direction), middles, xxxx(nearestPoint)) - endX;
        const auto offsetY = multiplyAdd(yyyy(direction), middles, yyyy(nearestPoint));
        const auto offsetZ = multiplyAdd(zzzz(direction), middles, zzzz(nearestPoint)) - endZ;
        const auto squaredOffsets = multiplyAdd(offsetX, offsetX, multiplyAdd(offsetY, offsetY, offsetZ * offsetZ));
        const auto squaredHalves = multiplySub(tubeRadius, tubeRadius, squaredOffsets);
        const auto halves = sqrt(max(squaredHalves, Zero<Float4>()));
        const auto sphereLanes = blendMasked(
            multiplyAdd(halves, Sides, middles), Infinity<Float4>(), squaredHalves <= Zero<Float4>()
        );

        // On the surface are the torus' crossings in the angle between the ends, and the spheres' ones outside of
        // it, on their end's side: there no other part of the tube is nearer
        const Float8 distances(torusLanes, sphereLanes);
        const auto pointX = multiplyAdd(Float8(xxxx(direction)), distances, Float8(xxxx(nearestPoint)));
        const auto pointZ = multiplyAdd(Float8(zzzz(direction)), distances, Float8(zzzz(nearestPoint)));
        const auto fromAxis = sqrt(multiplyAdd(pointX, pointX, pointZ * pointZ));
        const auto within = multiplyAdd(fromAxis, Float8(torus.endCosine), pointZ) * Parts;
        const auto onSurface = (within <= -Overlap) & (pointX * EndLanes >= Overlap);
        const auto crossings = blendMasked(
            Infinity<Float8>(), multiplyAdd(distances, Float8(perLength), Float8(shift)), onSurface
        );

        if (selfOcclusion(rayCast, originId))
        {
            const auto leaving = dot3(normalAt(torus, rayCast.ray.origin), direction) > Zero<Float>();
            startOut = ownTubeCrossing(crossings, leaving, torus.tubeRadius * x(perLength));
        }
        return crossings;
    }

    Float nearestIntersection(
        const RayCast& rayCast, const CappedTorusGeometry& torus, const Size2::ValueType originId
    ) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = crossings(rayCast, torus, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 outwardsAt(const CappedTorusGeometry& torus, const Float4& point) noexcept
    {
        const auto across = point * Across;
        const auto fromAxis = length3v(across);
        const auto beyondTheEnds = zzzz(point) > fromAxis * Float4(-torus.endCosine);
        const auto end = Float4(
            x(select(x(point) < Zero<Float>(), Float4(-torus.endSine), Float4(torus.endSine))), Zero<Float>(),
            -torus.endCosine, Zero<Float>()
        );
        return blendMasked(across / (fromAxis + Nudge), end, beyondTheEnds);
    }

    Float4 normalAt(const CappedTorusGeometry& torus, const Float4& point) noexcept
    {
        return normalize3(zeroW(point) - outwardsAt(torus, point) * Float4(torus.majorRadius()));
    }

    Float signedDistance(const CappedTorusGeometry& torus, const Float4& point) noexcept
    {
        // from the tube's center line: between the ends from the whole circle, beyond them from the end on the
        // point's side of the plane x = 0
        const auto majorRadius = Float4(torus.majorRadius());
        const auto fromAxis = length3v(point * Across);
        const auto fromCircle = blend<false, true, false, false>(
            blend<true, false, false, false>(Zero<Float4>(), fromAxis - majorRadius), point
        );
        const auto end = majorRadius * Float4(torus.endSine, Zero<Float>(), -torus.endCosine, Zero<Float>());
        const auto fromEnd = zeroW(blend<true, false, false, false>(point, abs(point)) - end);
        const auto beyondTheEnds = zzzz(multiplyAdd(fromAxis, Float4(torus.endCosine), point)) > Zero<Float4>();
        return x(length3v(blendMasked(fromCircle, fromEnd, beyondTheEnds))) - torus.tubeRadius;
    }
}
