#include "raytracing/geometry/forms/RoundCone.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/convex_span.h"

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

        // The span of a part of the form that the ray misses
        const Float4 NoEntry{Infinity<Float4>()};
        const Float4 NoExit{NegativeInfinity<Float4>()};

        // How much smaller than 1 both radii are where the form has a side: else the larger sphere fills it
        constexpr auto MinSideMargin = static_cast<Float>(1e-4);
    }

    RoundCone::RoundCone() noexcept : RoundCone(Half<Float>(), Half<Float>())
    {
    }

    RoundCone::RoundCone(const Float bottomRadiusIn, const Float topRadiusIn) noexcept
        : bottomRadius(clamp(bottomRadiusIn, Zero<Float>(), One<Float>())),
          topRadius(clamp(topRadiusIn, Zero<Float>(), One<Float>()))
    {
        assert(bottomRadiusIn >= Zero<Float>() && topRadiusIn >= Zero<Float>());
        assert(bottomRadiusIn <= One<Float>() && topRadiusIn <= One<Float>());
        auto bottomCenter = bottomRadius - One<Float>();
        auto topCenter = One<Float>() - topRadius;
        auto bottom = bottomRadius;
        auto top = topRadius;
        auto slope = Zero<Float>();
        auto offset = Zero<Float>();
        auto sideBottom = Zero<Float>();
        auto sideTop = Zero<Float>();
        auto sideElevation = Zero<Float>();
        auto sideLength = Zero<Float>();
        auto perDistance = Zero<Float>();
        // The side leans by the angle whose sine is the radii's difference per the centers' distance: 1 where the
        // larger sphere fills the form and holds the other one, which then shows alone (both lanes hold it, the side's
        // cone has no radius).
        if (const auto larger = max(bottom, top); larger > One<Float>() - MinSideMargin)
        {
            const auto center = bottom > top ? bottomCenter : topCenter;
            bottomCenter = topCenter = center;
            bottom = top = larger;
        }
        else
        {
            perDistance = One<Float>() / (topCenter - bottomCenter);
            const auto sine = (bottom - top) * perDistance;
            const auto cosine = vectorization::sqrt(One<Float>() - sine * sine);
            slope = -sine / cosine;
            offset = bottom / cosine - slope * bottomCenter;
            sideBottom = bottomCenter + sine * bottom;
            sideTop = topCenter + sine * top;
            sideElevation = vectorization::atan2(cosine, sine);
            sideLength = cosine * (topCenter - bottomCenter);
        }
        slopes = Float4(slope, One<Float>(), One<Float>(), Zero<Float>());
        offsets = Float4(offset, -bottomCenter, -topCenter, Zero<Float>());
        signs = Float4(NegativeOne<Float>(), One<Float>(), One<Float>(), Zero<Float>());
        squaredRadii = Float4(Zero<Float>(), bottom * bottom, top * top, Zero<Float>());
        sideHeights = Float4(sideBottom, sideTop, sideBottom, sideTop);
        centers = Float4(bottomCenter, topCenter, bottomCenter, topCenter);
        const auto quarterTurn = Half<Float>() * Pi<Float>();
        const auto way = bottom * (quarterTurn + sideElevation) + sideLength + top * (quarterTurn - sideElevation);
        meridian = Float4(sideElevation, sideLength, way, perDistance);
    }

    RoundCone::~RoundCone() = default;

    AxisAlignedBoundingBox RoundCone::getBounding() const noexcept
    {
        const auto radius = max(bottomRadius, topRadius);
        return AxisAlignedBoundingBox(
            Float4(-radius, NegativeOne<Float>(), -radius, One<Float>()),
            Float4(radius, One<Float>(), radius, One<Float>())
        );
    }

    namespace
    {
        // Where a span function finds none: x > y
        const Float4 Miss{One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};

        // The span of the ray's line in the solid: where it enters it (x) and leaves it (y), x > y where it misses
        [[nodiscard]] Float4 roundConeSpan(const RayCast& rayCast, const RoundCone& cone) noexcept
        {
            const auto& direction = rayCast.ray.direction;
            const auto shift = closestApproach(rayCast.ray);
            const auto origin = multiplyAdd(shift, direction, rayCast.ray.origin);

            // the three surfaces' quadratics a t^2 + 2 b t + c, one per lane: what lies across the axis is the same for
            // all, what lies along it each surface's own; the least nudge off 0 gives a ray along the side (a = 0) its
            // other crossing far away
            const auto directionAcross = direction * Across;
            const auto originAcross = origin * Across;
            const auto along = cone.slopes * yyyy(direction);
            const auto from = multiplyAdd(cone.slopes, yyyy(origin), cone.offsets);
            const auto signedAlong = cone.signs * along;
            const auto a = multiplyAdd(signedAlong, along, dot3v(directionAcross, directionAcross) + Nudge);
            const auto b = multiplyAdd(signedAlong, from, dot3v(directionAcross, originAcross));
            const auto c =
                multiplyAdd(cone.signs * from, from, dot3v(originAcross, originAcross) - cone.squaredRadii);
            const auto discriminants = multiplySub(b, b, a * c);
            // the lanes of surfaces the ray doesn't cross (a ray steeper than the side always crosses its cone)
            const auto missed = andnot(a < Zero<Float4>(), discriminants < Zero<Float4>());
            if ((isNegative(missed) & 7) == 7)
            {
                return Miss;
            }
            const auto roots = sqrt(max(discriminants, Zero<Float4>()));
            const auto q = b + (roots | (b & SignBit));

            // Their roots -q / a and -c / q, the crossings of the planes where the side begins and ends in the last
            // lane
            const auto slab = yyyy(origin) - cone.sideHeights;
            const auto first = blend<false, false, false, true>(q, xxxx(slab))
                / (Nudge + blend<false, false, false, true>(a, yyyy(direction)));
            const auto second = blend<false, false, false, true>(c, yyyy(slab))
                / (Nudge + blend<false, false, false, true>(q, yyyy(direction)));
            auto entries = shift - max(first, second);
            auto exits = shift - min(first, second);
            if ((isNegative(a) & 1) != 0)
            {
                // steeper than the side: inside it from the second crossing on where the ray runs along the nappe as
                // that widens, or up to the first one
                const auto widens = x(along) > Zero<Float>();
                const auto sideEntry = select(widens, exits, NegativeInfinity<Float4>());
                const auto sideExit = select(widens, Infinity<Float4>(), entries);
                entries = blend<true, false, false, false>(entries, sideEntry);
                exits = blend<true, false, false, false>(exits, sideExit);
            }

            // the truncated cone between the spheres: inside the side and between its planes
            const auto coneEntry = max(entries, wwww(entries));
            const auto coneExit = min(exits, wwww(exits));
            const auto empty = blend<false, false, false, true>(missed, MaskAll<Float4::VectorBoolType>())
                | blend<true, false, false, false>(Zero<Float4::VectorBoolType>(), coneEntry > coneExit);
            const auto partEntries = blendMasked(blend<true, false, false, false>(entries, coneEntry), NoEntry, empty);
            const auto partExits = blendMasked(blend<true, false, false, false>(exits, coneExit), NoExit, empty);
            return blend<false, true, false, false>(minv(partEntries), maxv(partExits));
        }
    }

    Float roundConeIntersection(const RayCast& rayCast, const RoundCone& cone, const Size2::ValueType originId) noexcept
    {
        return seenCrossing(rayCast, roundConeSpan(rayCast, cone), originId).distance;
    }

    Float4 RoundCone::centerAt(const Float4& point) const noexcept
    {
        // on the side it lies down the normal, which leans by the side's slope, else it is an end's
        const auto across = length3v(point * Across);
        return clamp(multiplyAdd(xxxx(slopes), across, yyyy(point)), xxxx(centers), yyyy(centers));
    }

    Float4 RoundCone::normalAt(const Float4& point) const noexcept
    {
        return normalize3(zeroW(point) - blend<false, true, false, false>(Zero<Float4>(), centerAt(point)));
    }

    namespace
    {
        // u around the axis, v the way along the meridian: around the bottom sphere up to the side, up the side, around
        // the top sphere, as far as the normal has turned and the center of the sphere at the point has risen
        Float4 roundConeCoordinates(const RoundCone& cone, const Float4& point, const Float4& normal) noexcept
        {
            // the azimuth from -z towards +x and the normal's angle over the horizon
            const auto angles = atan2(
                blend<false, true, true, true>(-zzzz(point), length3v(normal * Across)),
                blend<false, true, true, true>(xxxx(point), yyyy(normal))
            );
            const auto elevation = yyyy(angles);
            const auto sideElevation = xxxx(cone.meridian);
            const auto quarterTurn = Half<Float4>() * Float4(Pi<Float>());
            const auto radii = sqrt(cone.squaredRadii);
            const auto risen = (cone.centerAt(point) - xxxx(cone.centers)) * wwww(cone.meridian);
            const auto way = yyyy(radii) * (min(elevation, sideElevation) + quarterTurn) + risen * yyyy(cone.meridian)
                + zzzz(radii) * max(elevation - sideElevation, Zero<Float4>());
            const auto u = multiplyAdd(angles, Half<Float4>() * Float4(ReciprocalPi<Float>()), Half<Float4>());
            return blend<false, false, true, true>(
                blend<false, true, false, false>(u, way / zzzz(cone.meridian)), OneW<Float4>()
            );
        }

        void surfaceAt(
            const Float d, const RayCast& rayCast, const RoundCone& cone, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = cone.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = roundConeCoordinates(cone, msVertex, normal);
            intersectionOut.node = &cone;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const RoundCone& cone, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, cone, intersectionOut);
            return d;
        }
    }

    Float RoundCone::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            roundConeIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float RoundCone::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool RoundCone::isSolid() const noexcept
    {
        return true;
    }

    void RoundCone::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        addConvexSpan(
            rayCast, roundConeSpan(rayCast, *this), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void RoundCone::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
