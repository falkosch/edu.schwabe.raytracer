#include "raytracing/geometry/forms/CappedCone.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/convex_span.h"
#include "raytracing/geometry/forms/cylinder_coordinates.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};

        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // The caps' heights
        const Float4 CapHeights{NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()};
    }

    CappedCone::CappedCone() noexcept : CappedCone(One<Float>(), Zero<Float>())
    {
    }

    CappedCone::CappedCone(const Float bottomRadiusIn, const Float topRadiusIn) noexcept
        : bottomRadius(bottomRadiusIn), topRadius(topRadiusIn)
    {
        assert(bottomRadius >= Zero<Float>() && topRadius >= Zero<Float>() && bottomRadius + topRadius > Zero<Float>());
        const auto m = Half<Float>() * (bottomRadius + topRadius);
        const auto k = Half<Float>() * (topRadius - bottomRadius);
        slopes = Float4(One<Float>(), k, One<Float>(), Zero<Float>());
        signedSlopes = Float4(One<Float>(), -k, One<Float>(), Zero<Float>());
        offsets = Float4(Zero<Float>(), m, Zero<Float>(), Zero<Float>());
    }

    CappedCone::~CappedCone() = default;

    AxisAlignedBoundingBox CappedCone::getBounding() const noexcept
    {
        const auto radius = max(bottomRadius, topRadius);
        return AxisAlignedBoundingBox(
            Float4(-radius, NegativeOne<Float>(), -radius, One<Float>()),
            Float4(radius, One<Float>(), radius, One<Float>())
        );
    }

    ASizeT CappedCone::getFaceCount() const noexcept
    {
        return ASizeT{3};
    }

    namespace
    {
        // The span of the ray's line in the cone (x > y where it misses) and the surfaces where it enters and leaves
        struct ConeSpan
        {
            Float4 span;
            ASizeT entrySurface;
            ASizeT exitSurface;
        };

        [[nodiscard]] ConeSpan coneSpan(const RayCast& rayCast, const CappedCone& cone) noexcept
        {
        const auto& direction = rayCast.ray.direction;
        const auto shift = closestApproach(rayCast.ray);
        const auto origin = multiplyAdd(shift, direction, rayCast.ray.origin);

        // The side: x^2 + z^2 = w^2 with the radius w = m + k y between the caps. Along the ray, (x, w, z) runs from
        // (ox, m + k oy, oz) along (dx, k dy, dz): the quadratic a t^2 + 2 b t + c of the signature (+, -, +), its
        // coefficients broadcast. The least nudge off 0 gives a ray along the side (a = 0) its other crossing far away.
        const auto along = direction * cone.slopes;
        const auto signedAlong = direction * cone.signedSlopes;
        const auto from = multiplyAdd(origin, cone.slopes, cone.offsets);
        const auto signedFrom = multiplySub(origin, cone.signedSlopes, cone.offsets);
        const auto a = dot3v(signedAlong, along) + Nudge;
        const auto b = dot3v(signedFrom, along);
        const auto c = dot3v(signedFrom, from);
        const auto discriminant = multiplySub(b, b, a * c);
        const auto steep = isNegative(a) != 0;
        if (!steep && isNegative(discriminant) != 0)
        {
            return {
                Float4(One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()), CappedCone::Side, CappedCone::Side
            };
        }
        const auto root = sqrt(max(discriminant, Zero<Float4>()));
        const auto q = b + (root | (b & SignBit));

        // where the ray crosses the caps' planes (x, y) and the side's roots -q / a and -c / q (z, w), in one division,
        // the crossings negated; a ray along the planes (nudged) crosses them far away
        const auto numerators =
            blend<false, false, true, true>(yyyy(origin) - CapHeights, blend<false, false, false, true>(q, c));
        const auto divisors =
            Nudge + blend<false, false, true, true>(yyyy(direction), blend<false, false, false, true>(a, q));
        const auto crossings = shift - numerators / divisors;
        const auto swapped = yxwz(crossings);
        const auto nearer = min(crossings, swapped);
        const auto farther = max(crossings, swapped);

        // Between the planes is only the nappe of positive radii. A ray steeper than the side (a < 0) is inside it from
        // its second crossing on where it runs along the nappe as that widens, or up to its first one.
        const auto caps = blend<false, true, false, false>(nearer, farther);
        auto side = zwzw(blend<false, false, false, true>(nearer, farther));
        if (steep)
        {
            side = select(
                y(along) > Zero<Float>(), blend<false, true, false, true>(yxwz(side), Infinity<Float4>()),
                blend<true, false, true, false>(yxwz(side), NegativeInfinity<Float4>())
            );
        }

        // inside the cone: between the planes and inside the side, from the later entry to the earlier exit
        const auto span = blend<false, true, false, false>(max(caps, side), min(caps, side));

        // its surfaces: a cap where that bounds the span, the bottom or the top as the ray runs up or down
        const auto capBounds = isNegative(blend<false, true, false, false>(caps > side, caps < side));
        const auto upwards = y(direction) > Zero<Float>();
        const auto entryCap = upwards ? CappedCone::Bottom : CappedCone::Top;
        const auto exitCap = upwards ? CappedCone::Top : CappedCone::Bottom;
        return {
            span, (capBounds & 1) != 0 ? entryCap : CappedCone::Side, (capBounds & 2) != 0 ? exitCap : CappedCone::Side
        };
        }
    }

    CappedCone::Hit
    cappedConeIntersection(const RayCast& rayCast, const CappedCone& cone, const Size2::ValueType originId) noexcept
    {
        const auto [span, entrySurface, exitSurface] = coneSpan(rayCast, cone);
        const auto [distance, crossingSide] = seenCrossing(rayCast, span, originId);
        return {distance, crossingSide == ConvexCrossing::Entry ? entrySurface : exitSurface};
    }

    Float4 CappedCone::normalAt(const Float4& point, const ASizeT surface) const noexcept
    {
        // the side's gradient (x, -k w, z) with the radius w = m + k y, the caps' -y and +y
        const auto radius = multiplyAdd(yyyy(point), yyyy(slopes), yyyy(offsets));
        const auto gradient = blend<false, true, false, false>(zeroW(point), yyyy(signedSlopes) * radius);
        const auto capNormal = select(surface == Bottom, -OneY<Float4>(), OneY<Float4>());
        return select(surface >= Bottom, capNormal, normalize3(gradient));
    }

    namespace
    {
        void surfaceAt(
            const CappedCone::Hit& hit, const RayCast& rayCast, const CappedCone& cone,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, hit.distance);
            const auto normal = cone.normalAt(msVertex, hit.surface);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;

            if (hit.surface == CappedCone::Side)
            {
                intersectionOut.texCoords = cylinderSideCoordinates(msVertex);
            }
            else
            {
                const auto radius = hit.surface == CappedCone::Top ? cone.topRadius : cone.bottomRadius;
                intersectionOut.texCoords = cylinderCapCoordinates(msVertex, normal, Float4(radius));
            }
            intersectionOut.node = &cone;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const CappedCone::Hit& hit, const RayCast& rayCast, const CappedCone& cone,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, hit.distance))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(hit, rayCast, cone, intersectionOut);
            return hit.distance;
        }
    }

    Float CappedCone::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            cappedConeIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float CappedCone::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool CappedCone::isSolid() const noexcept
    {
        return true;
    }

    void CappedCone::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        const auto [span, entrySurface, exitSurface] = coneSpan(rayCast, *this);
        addConvexSpan(
            rayCast, span, reinterpret_cast<ASizeT>(this), static_cast<UInt_32>(entrySurface),
            static_cast<UInt_32>(exitSurface), spansOut
        );
    }

    void CappedCone::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(Hit{bound.distance, bound.surface}, rayCast, *this, intersectionOut);
    }
}
