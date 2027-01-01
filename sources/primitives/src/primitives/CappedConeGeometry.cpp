#include "primitives/CappedConeGeometry.h"
#include "../stdafx.h"

#include "primitives/ConvexCrossing.h"
#include "primitives/closest_approach.h"

#include <cassert>

namespace primitives
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};

        // Added to a divisor, it changes none but 0
        const Float4 Nudge{static_cast<Float>(1e-12)};

        // The caps' heights
        const Float4 CapHeights{NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()};
    }

    CappedConeGeometry::CappedConeGeometry() noexcept : CappedConeGeometry(One<Float>(), Zero<Float>())
    {
    }

    CappedConeGeometry::CappedConeGeometry(const Float bottomRadiusIn, const Float topRadiusIn) noexcept
        : bottomRadius(bottomRadiusIn), topRadius(topRadiusIn)
    {
        assert(bottomRadius >= Zero<Float>() && topRadius >= Zero<Float>() && bottomRadius + topRadius > Zero<Float>());
        const auto m = Half<Float>() * (bottomRadius + topRadius);
        const auto k = Half<Float>() * (topRadius - bottomRadius);
        slopes = Float4(One<Float>(), k, One<Float>(), Zero<Float>());
        signedSlopes = Float4(One<Float>(), -k, One<Float>(), Zero<Float>());
        offsets = Float4(Zero<Float>(), m, Zero<Float>(), Zero<Float>());
    }

    AxisAlignedBoundingBox bounding(const CappedConeGeometry& cone) noexcept
    {
        const auto radius = max(cone.bottomRadius, cone.topRadius);
        return AxisAlignedBoundingBox(
            Float4(-radius, NegativeOne<Float>(), -radius, One<Float>()),
            Float4(radius, One<Float>(), radius, One<Float>())
        );
    }

    CappedConeGeometry::Span crossings(const Ray& ray, const CappedConeGeometry& cone) noexcept
    {
        const auto& direction = ray.direction;
        const auto shift = closestApproach(ray);
        const auto origin = multiplyAdd(shift, direction, ray.origin);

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
            return {OneX<Float4>(), CappedConeGeometry::Side, CappedConeGeometry::Side};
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
        auto caps = blend<false, true, false, false>(nearer, farther);

        // A ray along the caps' planes is between them all the way or nowhere, one in a cap's plane too: by the nudged
        // division it entered or left there at its closest approach, and its reverse had the other half. Rare, so a
        // branch.
        if (isNegative(abs(yyyy(direction)) <= Nudge) != 0)
        {
            const auto everywhere = blend<false, true, false, false>(NegativeInfinity<Float4>(), Infinity<Float4>());
            caps = blendMasked(everywhere ^ SignBit, everywhere, abs(yyyy(origin)) <= One<Float4>());
        }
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
        const auto entryCap = upwards ? CappedConeGeometry::Bottom : CappedConeGeometry::Top;
        const auto exitCap = upwards ? CappedConeGeometry::Top : CappedConeGeometry::Bottom;
        return {
            span, (capBounds & 1) != 0 ? entryCap : CappedConeGeometry::Side,
            (capBounds & 2) != 0 ? exitCap : CappedConeGeometry::Side
        };
    }

    CappedConeGeometry::Hit nearestIntersection(
        const RayCast& rayCast, const CappedConeGeometry& cone, const Size2::ValueType originId
    ) noexcept
    {
        const auto [span, entrySurface, exitSurface] = crossings(rayCast.ray, cone);
        const auto [distance, crossingSide] = seenCrossing(rayCast, span, originId);
        return {distance, crossingSide == ConvexCrossing::Entry ? entrySurface : exitSurface};
    }

    Float4 normalAt(const CappedConeGeometry& cone, const Float4& point, const ASizeT surface) noexcept
    {
        // the side's gradient (x, -k w, z) with the radius w = m + k y, the caps' -y and +y
        const auto radius = multiplyAdd(yyyy(point), yyyy(cone.slopes), yyyy(cone.offsets));
        const auto gradient = blend<false, true, false, false>(zeroW(point), yyyy(cone.signedSlopes) * radius);
        const auto capNormal = select(surface == CappedConeGeometry::Bottom, -OneY<Float4>(), OneY<Float4>());
        return select(surface >= CappedConeGeometry::Bottom, capNormal, normalize3(gradient));
    }

    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Float signedDistance(const CappedConeGeometry& cone, const Float4& point) noexcept
    {
        // In the meridian plane, the point's distance from the axis and its height: beyond the nearer cap's rim and
        // above its plane, and from the nearest point of the side's line, which runs from the top's rim (along 0) to
        // the bottom's (1)
        const auto across = length3v(point * Across);
        const auto height = yyyy(point);
        const auto top = Float4(cone.topRadius);
        const auto slope = Float4(cone.topRadius - cone.bottomRadius);
        const auto capRadius = select(height < Zero<Float4>(), Float4(cone.bottomRadius), top);
        const auto beyondCap = max(across - capRadius, Zero<Float4>());
        const auto above = abs(height) - One<Float4>();
        const auto fromTop = One<Float4>() - height;
        const auto squaredLength = multiplyAdd(slope, slope, Float4(static_cast<Float>(4)));
        const auto along = clamp(
            multiplyAdd(top - across, slope, fromTop + fromTop) / squaredLength, Zero<Float4>(), One<Float4>()
        );
        const auto beyondSide = multiplyAdd(slope, along, across - top);
        const auto aboveSide = along + along - fromTop;

        // both offsets' lengths at once: the cap's in the lanes x and y, the side's in z and w
        const auto offsets = blend<false, true, false, true>(
            blend<false, false, true, true>(beyondCap, beyondSide), blend<false, false, true, true>(above, aboveSide)
        );
        const auto squares = offsets * offsets;
        const auto lengths = sqrt(squares + yxwz(squares));
        const auto distance = min(lengths, zwxy(lengths));
        const auto inside = (beyondSide < Zero<Float4>()) & (above < Zero<Float4>());
        return x(select(inside, -distance, distance));
    }
}
