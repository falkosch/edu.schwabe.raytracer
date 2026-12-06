#include "raytracing/geometry/forms/CappedTorus.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/torus_crossings.h"
#include "raytracing/geometry/forms/tube_coordinates.h"
#include "raytracing/geometry/forms/tube_crossing.h"
#include "raytracing/geometry/forms/tube_spans.h"

#include <cassert>

namespace raytracer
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

    CappedTorus::CappedTorus() noexcept : CappedTorus(static_cast<Float>(0.25), static_cast<Float>(0.75) * Pi<Float>())
    {
    }

    CappedTorus::CappedTorus(const Float tubeRadiusIn, const Float halfAngleIn) noexcept
        : tubeRadius(min(tubeRadiusIn, Half<Float>())), halfAngle(min(halfAngleIn, Pi<Float>())),
          endSine(max(vectorization::sin(halfAngle), Zero<Float>())), endCosine(vectorization::cos(halfAngle))
    {
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>());
        assert(halfAngleIn >= Zero<Float>());
    }

    CappedTorus::~CappedTorus() = default;

    Float CappedTorus::majorRadius() const noexcept
    {
        return One<Float>() - tubeRadius;
    }

    AxisAlignedBoundingBox CappedTorus::getBounding() const noexcept
    {
        const auto width = endCosine <= Zero<Float>() ? One<Float>() : majorRadius() * endSine + tubeRadius;
        const auto end = tubeRadius - majorRadius() * endCosine;
        return AxisAlignedBoundingBox(
            Float4(-width, -tubeRadius, NegativeOne<Float>(), One<Float>()),
            Float4(width, tubeRadius, end, One<Float>())
        );
    }

    namespace
    {
        // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there
        // are none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, else 0)
        [[nodiscard]] Float8 cappedTorusLanes(
            const RayCast& rayCast, const CappedTorus& torus, const Size2::ValueType originId, Float& startOut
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
                const auto leaving = dot3(torus.normalAt(rayCast.ray.origin), direction) > Zero<Float>();
                startOut = ownTubeCrossing(crossings, leaving, torus.tubeRadius * x(perLength));
            }
            return crossings;
        }
    }

    Float cappedTorusIntersection(
        const RayCast& rayCast, const CappedTorus& torus, const Size2::ValueType originId
    ) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = cappedTorusLanes(rayCast, torus, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 CappedTorus::outwardsAt(const Float4& point) const noexcept
    {
        const auto across = point * Across;
        const auto fromAxis = length3v(across);
        const auto beyondTheEnds = zzzz(point) > fromAxis * Float4(-endCosine);
        const auto end = Float4(
            x(select(x(point) < Zero<Float>(), Float4(-endSine), Float4(endSine))), Zero<Float>(), -endCosine,
            Zero<Float>()
        );
        return blendMasked(across / (fromAxis + Nudge), end, beyondTheEnds);
    }

    Float4 CappedTorus::normalAt(const Float4& point) const noexcept
    {
        return normalize3(zeroW(point) - outwardsAt(point) * Float4(majorRadius()));
    }

    namespace
    {
        // The way along the tube from one end to the other, per the whole: along its center between the ends, as far as
        // that has turned, and around the spheres beyond them, as far as the normal leans along the tube
        Float4 alongCappedTorus(const CappedTorus& torus, const Float4& angles) noexcept
        {
            const Float4 radii(torus.majorRadius(), Zero<Float>(), torus.tubeRadius, Zero<Float>());
            const Float4 ends(torus.halfAngle, Zero<Float>(), Half<Float>() * Pi<Float>(), Zero<Float>());
            return multiplyAdd(Half<Float4>(), dot3v(angles, radii) / dot3v(ends, radii), Half<Float4>());
        }

        void surfaceAt(
            const Float d, const RayCast& rayCast, const CappedTorus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = torus.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, torus.outwardsAt(msVertex));
            intersectionOut.texCoords = tubeCoordinates(alongCappedTorus(torus, angles), angles);
            intersectionOut.node = &torus;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const CappedTorus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, torus, intersectionOut);
            return d;
        }
    }

    Float CappedTorus::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            cappedTorusIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float CappedTorus::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool CappedTorus::isSolid() const noexcept
    {
        return true;
    }

    void CappedTorus::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = cappedTorusLanes(rayCast, *this, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void CappedTorus::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
