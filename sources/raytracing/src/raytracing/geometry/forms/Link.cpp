#include "raytracing/geometry/forms/Link.h"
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

        // Per half circle its direction, and per crossing of the straight parts theirs across
        const Float8 HalfCircles{One<Float4>(), NegativeOne<Float4>()};
        const Float4 Lines{One<Float>(), One<Float>(), NegativeOne<Float>(), NegativeOne<Float>()};

        // How far the parts overlap, so that rounding doesn't leave a gap between them, where they are the same within
        // a square of it
        constexpr auto Overlap = static_cast<Float>(1e-5);
    }

    Link::Link() noexcept : Link(Half<Float>(), static_cast<Float>(0.15))
    {
    }

    Link::Link(const Float halfWidthIn, const Float tubeRadiusIn) noexcept
        : halfWidth(min(halfWidthIn, One<Float>())), tubeRadius(min(tubeRadiusIn, Half<Float>() * halfWidth))
    {
        assert(halfWidthIn > Zero<Float>() && halfWidthIn <= One<Float>());
        assert(tubeRadiusIn > Zero<Float>() && tubeRadiusIn <= Half<Float>() * halfWidthIn);
    }

    Link::~Link() = default;

    Float Link::majorRadius() const noexcept
    {
        return halfWidth - tubeRadius;
    }

    Float Link::halfLength() const noexcept
    {
        return One<Float>() - halfWidth;
    }

    AxisAlignedBoundingBox Link::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), -tubeRadius, -halfWidth, One<Float>()),
            Float4(One<Float>(), tubeRadius, halfWidth, One<Float>())
        );
    }

    namespace
    {
        // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there
        // are none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, else 0)
        void linkLanes(
            const RayCast& rayCast, const Link& link, const Size2::ValueType originId, Float8& torusLanesOut,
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
                const auto leaving = dot3(link.normalAt(rayCast.ray.origin), direction) > Zero<Float>();
                const auto radius = link.tubeRadius * x(perLength);
                startOut =
                    max(ownTubeCrossing(torusLanes, leaving, radius), ownTubeCrossing(lineLanes, leaving, radius));
            }
        }
    }

    Float linkIntersection(const RayCast& rayCast, const Link& link, const Size2::ValueType originId) noexcept
    {
        auto torusLanes = Infinity<Float8>();
        auto lineLanes = Infinity<Float8>();
        auto start = Zero<Float>();
        linkLanes(rayCast, link, originId, torusLanes, lineLanes, start);
        return tubeDistance(
            rayCast,
            min(nearestTubeCrossing(rayCast, torusLanes, start), nearestTubeCrossing(rayCast, lineLanes, start))
        );
    }

    Float4 Link::outwardsAt(const Float4& point) const noexcept
    {
        const auto across = point * Across;
        const auto length = Float4(halfLength());
        const auto center = blend<true, false, false, false>(Zero<Float4>(), clamp(across, length ^ SignBit, length));
        const auto fromCenter = across - center;
        return fromCenter / (length3v(fromCenter) + Nudge);
    }

    Float4 Link::normalAt(const Float4& point) const noexcept
    {
        const auto length = Float4(halfLength());
        const auto position = zeroW(point);
        const auto center = blend<true, false, false, false>(Zero<Float4>(), clamp(position, length ^ SignBit, length));
        return normalize3(position - center - outwardsAt(point) * Float4(majorRadius()));
    }

    namespace
    {
        // The way along the tube's center, per the whole, from the middle of the straight part towards +z over -x, the
        // one towards -z (0.5) and +x: along the straight parts, and around the half circles as far as it has turned
        Float4 alongLink(const Link& link, const Float4& point, const Float4& angles) noexcept
        {
            const auto length = Float4(link.halfLength());
            const auto halfCircle = Float4(link.majorRadius() * Pi<Float>());
            const auto half = multiplyAdd(Two<Float4>(), length, halfCircle);
            const auto line = clamp(xxxx(point), length ^ SignBit, length);
            const auto turned = xxxx(angles) * Float4(link.majorRadius());
            const auto behind = (zzzz(point) > Zero<Float4>()) & (abs(xxxx(point)) < length);
            const auto way = blendMasked(turned + line, (half | (line & SignBit)) - line, behind);
            return multiplyAdd(Half<Float4>(), way / half, Half<Float4>());
        }

        void surfaceAt(
            const Float d, const RayCast& rayCast, const Link& link, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = link.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, link.outwardsAt(msVertex));
            intersectionOut.texCoords = tubeCoordinates(alongLink(link, msVertex, angles), angles);
            intersectionOut.node = &link;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Link& link, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, link, intersectionOut);
            return d;
        }
    }

    Float Link::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            linkIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Link::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Link::isSolid() const noexcept
    {
        return true;
    }

    void Link::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto torusLanes = Infinity<Float8>();
        auto lineLanes = Infinity<Float8>();
        auto start = Zero<Float>();
        linkLanes(rayCast, *this, reinterpret_cast<ASizeT>(this), torusLanes, lineLanes, start);
        addTubeSpans(rayCast, torusLanes, lineLanes, start, spansOut);
    }

    void Link::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
