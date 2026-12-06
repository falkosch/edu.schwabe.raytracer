#include "raytracing/geometry/forms/Torus.h"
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
        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Torus::Torus() noexcept : Torus(static_cast<Float>(0.25))
    {
    }

    Torus::Torus(const Float tubeRadiusIn) noexcept : tubeRadius(min(tubeRadiusIn, Half<Float>()))
    {
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>());
    }

    Torus::~Torus() = default;

    Float Torus::majorRadius() const noexcept
    {
        return One<Float>() - tubeRadius;
    }

    AxisAlignedBoundingBox Torus::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), -tubeRadius, NegativeOne<Float>(), One<Float>()),
            Float4(One<Float>(), tubeRadius, One<Float>(), One<Float>())
        );
    }

    namespace
    {
        // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there
        // are none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, else 0)
        [[nodiscard]] Float8 torusLanes(
            const RayCast& rayCast, const Torus& torus, const Size2::ValueType originId, Float& startOut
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
                const auto leaving = dot3(torus.normalAt(rayCast.ray.origin), direction) > Zero<Float>();
                startOut = ownTubeCrossing(lanes, leaving, torus.tubeRadius * x(perLength));
            }
            return lanes;
        }
    }

    Float torusIntersection(const RayCast& rayCast, const Torus& torus, const Size2::ValueType originId) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = torusLanes(rayCast, torus, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 Torus::normalAt(const Float4& point) const noexcept
    {
        // away from the tube's center, which lies across the axis
        const auto across = point * Across;
        const auto fromAxis = length3v(across);
        return normalize3(zeroW(point) - across * (Float4(majorRadius()) / (fromAxis + Nudge)));
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const Torus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = torus.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, normalize3(msVertex * Across));
            const auto turned = multiplyAdd(angles, Half<Float4>() * Float4(ReciprocalPi<Float>()), Half<Float4>());
            intersectionOut.texCoords = tubeCoordinates(xxxx(turned), angles);
            intersectionOut.node = &torus;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Torus& torus, FacetIntersection& intersectionOut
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

    Float Torus::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            torusIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Torus::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Torus::isSolid() const noexcept
    {
        return true;
    }

    void Torus::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = torusLanes(rayCast, *this, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void Torus::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
