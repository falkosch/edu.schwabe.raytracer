#include "raytracing/geometry/forms/RoundedCylinder.h"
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

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // The caps' heights
        const Float4 CapHeights{NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()};

        // Into the solid: forwards from the entry (lane x), backwards from the exit (y)
        const Float4 Inwards{One<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()};

        // The least rounding: the normals follow from the way from the core to the surface, whose digits it keeps
        constexpr auto MinRounding = static_cast<Float>(1e-3);

        // The most steps to a rim's torus, and how short a step is that is the last one, per rounding: each leaves
        // about the cube of the way left, by which a parabola that touches the distance from the core leaves it
        constexpr ASizeT RimSteps = 6;
        const Float4 LastStep{static_cast<Float>(0.005)};
    }

    RoundedCylinder::RoundedCylinder() noexcept : RoundedCylinder(One<Float>(), static_cast<Float>(0.2))
    {
    }

    RoundedCylinder::RoundedCylinder(const Float radiusIn, const Float roundingIn) noexcept
        : radius(radiusIn), rounding(min(max(roundingIn, MinRounding), min(radiusIn, One<Float>())))
    {
        assert(radiusIn > Zero<Float>() && roundingIn >= Zero<Float>());
        assert(roundingIn <= radiusIn && roundingIn <= One<Float>());
    }

    RoundedCylinder::~RoundedCylinder() = default;

    AxisAlignedBoundingBox RoundedCylinder::getBounding() const noexcept
    {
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
        [[nodiscard]] Float4 roundedCylinderSpan(const RayCast& rayCast, const RoundedCylinder& cylinder) noexcept
        {
            const auto& direction = rayCast.ray.direction;
            const auto shift = closestApproach(rayCast.ray);
            const auto origin = multiplyAdd(shift, direction, rayCast.ray.origin);

            // The ray's span in the sharp cylinder: the side's quadratic a t^2 + 2 b t + c, its roots and the caps'
            // planes in one division (as the capped cone's, whose side never narrows here)
            const auto directionAcross = direction * Across;
            const auto originAcross = origin * Across;
            const auto a = dot3v(directionAcross, directionAcross) + Nudge;
            const auto b = dot3v(directionAcross, originAcross);
            const auto c = dot3v(originAcross, originAcross) - Float4(cylinder.radius * cylinder.radius);
            const auto discriminant = multiplySub(b, b, a * c);
            if (isNegative(discriminant) != 0)
            {
                return Miss;
            }
            const auto root = sqrt(discriminant);
            const auto q = b + (root | (b & SignBit));
            const auto numerators =
                blend<false, false, true, true>(yyyy(origin) - CapHeights, blend<false, false, false, true>(q, c));
            const auto divisors =
                Nudge + blend<false, false, true, true>(yyyy(direction), blend<false, false, false, true>(a, q));
            const auto crossings = numerators / divisors ^ SignBit;
            const auto swapped = yxwz(crossings);
            const auto bounds = blend<false, true, false, true>(min(crossings, swapped), max(crossings, swapped));
            const auto side = zwzw(bounds);
            auto span = blend<false, true, false, false>(max(bounds, side), min(bounds, side));
            if (!(x(span) <= y(span)))
            {
                return Miss;
            }

            // The points where it enters (lane x) and leaves (y): at a rim where they lie beyond the core both across
            // the axis and along it
            const auto coreRadius = Float4(cylinder.radius - cylinder.rounding);
            const auto coreHeight = Float4(One<Float>() - cylinder.rounding);
            auto pointX = multiplyAdd(xxxx(direction), span, xxxx(origin));
            auto pointY = multiplyAdd(yyyy(direction), span, yyyy(origin));
            auto pointZ = multiplyAdd(zzzz(direction), span, zzzz(origin));
            auto fromAxis = sqrt(multiplyAdd(pointX, pointX, pointZ * pointZ));
            const auto atRim = (fromAxis > coreRadius) & (abs(pointY) > coreHeight);
            if ((isNegative(atRim) & 3) == 0)
            {
                return span + shift;
            }

            // From there inwards: the squared distance from the core per the point's offsets from it across the axis
            // and along it, f = across^2 + along^2 - rounding^2, is convex, and the parabola that touches it, f + 2 g s
            // + h s^2, crosses 0 near where f does, or has its lowest point near that of f where the ray passes the rim
            const auto directionX = xxxx(direction) * Inwards;
            const auto directionY = yyyy(direction) * Inwards;
            const auto directionZ = zzzz(direction) * Inwards;
            const auto rounding = Float4(cylinder.rounding);
            const auto squaredRounding = rounding * rounding;
            auto inwards = Zero<Float4>();
            auto missed = Zero<Float4::VectorBoolType>();
            for (auto step = Zero<ASizeT>(); step < RimSteps; ++step)
            {
                const auto across = fromAxis - coreRadius;
                const auto along = abs(pointY) - coreHeight;
                const auto perFromAxis = One<Float4>() / (fromAxis + Nudge);
                const auto outwards = multiplyAdd(pointX, directionX, pointZ * directionZ) * perFromAxis;
                const auto acrossChange = blendMasked(Zero<Float4>(), outwards, across > Zero<Float4>());
                const auto alongChange =
                    blendMasked(Zero<Float4>(), directionY ^ (pointY & SignBit), along > Zero<Float4>());
                const auto beyondAcross = max(across, Zero<Float4>());
                const auto beyondAlong = max(along, Zero<Float4>());
                const auto f = multiplyAdd(
                    beyondAcross, beyondAcross, multiplySub(beyondAlong, beyondAlong, squaredRounding)
                );
                const auto g = multiplyAdd(beyondAcross, acrossChange, beyondAlong * alongChange);
                const auto bend = beyondAcross * perFromAxis * negativeMultiplyAdd(outwards, outwards, a);
                const auto h =
                    multiplyAdd(acrossChange, acrossChange, multiplyAdd(alongChange, alongChange, bend)) + Nudge;
                const auto reduced = multiplySub(g, g, f * h);
                missed = (reduced < Zero<Float4>()) | ((g >= Zero<Float4>()) & (f > Zero<Float4>()));
                const auto toRoot = f / (sqrt(max(reduced, Zero<Float4>())) - g);
                const auto toLowest = g / h ^ SignBit;
                const auto further = blendMasked(toRoot, toLowest, missed);
                inwards = inwards + further;
                if ((isNegative(atRim & (abs(further) > LastStep * rounding)) & 3) == 0)
                {
                    break;
                }

                const auto distances = multiplyAdd(inwards, Inwards, span);
                pointX = multiplyAdd(xxxx(direction), distances, xxxx(origin));
                pointY = multiplyAdd(yyyy(direction), distances, yyyy(origin));
                pointZ = multiplyAdd(zzzz(direction), distances, zzzz(origin));
                fromAxis = sqrt(multiplyAdd(pointX, pointX, pointZ * pointZ));
            }
            if ((isNegative(missed & atRim) & 3) != 0)
            {
                return Miss;
            }
            span = blendMasked(span, multiplyAdd(inwards, Inwards, span), atRim);
            return span + shift;
        }
    }

    Float roundedCylinderIntersection(
        const RayCast& rayCast, const RoundedCylinder& cylinder, const Size2::ValueType originId
    ) noexcept
    {
        return seenCrossing(rayCast, roundedCylinderSpan(rayCast, cylinder), originId).distance;
    }

    Float4 RoundedCylinder::normalAt(const Float4& point) const noexcept
    {
        // away from the core's nearest point
        const auto position = zeroW(point);
        const auto coreRadius = Float4(radius - rounding);
        const auto coreHeight = Float4(One<Float>() - rounding);
        const auto fromAxis = length3v(position * Across);
        const auto across = position * (min(fromAxis, coreRadius) / (fromAxis + Nudge));
        const auto along = clamp(position, coreHeight ^ SignBit, coreHeight);
        return normalize3(position - blend<false, true, false, false>(across, along));
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const RoundedCylinder& cylinder, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = cylinder.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto onCap = vectorization::abs(y(normal)) > Sin45<Float>();
            intersectionOut.texCoords = onCap ? cylinderCapCoordinates(msVertex, normal, Float4(cylinder.radius))
                                              : cylinderSideCoordinates(msVertex);
            intersectionOut.node = &cylinder;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const RoundedCylinder& cylinder, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, cylinder, intersectionOut);
            return d;
        }
    }

    Float RoundedCylinder::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            roundedCylinderIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float RoundedCylinder::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool RoundedCylinder::isSolid() const noexcept
    {
        return true;
    }

    void RoundedCylinder::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        addConvexSpan(
            rayCast, roundedCylinderSpan(rayCast, *this), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(),
            Zero<UInt_32>(), spansOut
        );
    }

    void RoundedCylinder::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
