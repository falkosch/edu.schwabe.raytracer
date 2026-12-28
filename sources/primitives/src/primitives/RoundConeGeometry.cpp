#include "primitives/RoundConeGeometry.h"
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

        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // The span of a part of the form that the ray misses
        const Float4 NoEntry{Infinity<Float4>()};
        const Float4 NoExit{NegativeInfinity<Float4>()};

        // How much smaller than 1 both radii are where the form has a side: else the larger sphere fills it
        constexpr auto MinSideMargin = static_cast<Float>(1e-4);
    }

    RoundConeGeometry::RoundConeGeometry() noexcept : RoundConeGeometry(Half<Float>(), Half<Float>())
    {
    }

    RoundConeGeometry::RoundConeGeometry(const Float bottomRadiusIn, const Float topRadiusIn) noexcept
        : bottomRadius(vectorization::clamp(bottomRadiusIn, Zero<Float>(), One<Float>())),
          topRadius(vectorization::clamp(topRadiusIn, Zero<Float>(), One<Float>()))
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

    AxisAlignedBoundingBox bounding(const RoundConeGeometry& cone) noexcept
    {
        const auto radius = max(cone.bottomRadius, cone.topRadius);
        return AxisAlignedBoundingBox(
            Float4(-radius, NegativeOne<Float>(), -radius, One<Float>()),
            Float4(radius, One<Float>(), radius, One<Float>())
        );
    }

    namespace
    {
        // Where a span function finds none: x > y
        Float4 miss() noexcept
        {
            return OneX<Float4>();
        }
    }

    Float4 crossings(const Ray& ray, const RoundConeGeometry& cone) noexcept
    {
        const auto& direction = ray.direction;
        const auto shift = closestApproach(ray);
        const auto origin = multiplyAdd(shift, direction, ray.origin);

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
            return miss();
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

    Float
    nearestIntersection(const RayCast& rayCast, const RoundConeGeometry& cone, const Size2::ValueType originId) noexcept
    {
        return seenCrossing(rayCast, crossings(rayCast.ray, cone), originId).distance;
    }

    Float4 centerAt(const RoundConeGeometry& cone, const Float4& point) noexcept
    {
        // on the side it lies down the normal, which leans by the side's slope, else it is an end's
        const auto across = length3v(point * Across);
        return clamp(multiplyAdd(xxxx(cone.slopes), across, yyyy(point)), xxxx(cone.centers), yyyy(cone.centers));
    }

    Float4 normalAt(const RoundConeGeometry& cone, const Float4& point) noexcept
    {
        return normalize3(zeroW(point) - blend<false, true, false, false>(Zero<Float4>(), centerAt(cone, point)));
    }

    Float signedDistance(const RoundConeGeometry& cone, const Float4& point) noexcept
    {
        // The spheres as the test has them (the larger one alone where it fills the form: both centers are its, and
        // the side leans by a sine of 0), their radii in the lanes y and z
        const auto radii = sqrt(cone.squaredRadii);
        const auto bottomRadius = yyyy(radii);
        const auto sine = (bottomRadius - zzzz(radii)) * wwww(cone.meridian);
        const auto cosine = sqrt(negativeMultiplyAdd(sine, sine, One<Float4>()));

        // in the meridian plane, from the bottom sphere's center: along the side and off it
        const auto across = length3v(point * Across);
        const auto ups = yyyy(point) - cone.centers;
        const auto up = xxxx(ups);
        const auto along = multiplySub(cosine, up, sine * across);
        const auto sideLength = cosine * (yyyy(cone.centers) - xxxx(cone.centers));
        const auto fromSide = multiplyAdd(cosine, across, multiplySub(sine, up, bottomRadius));

        // from the spheres (x the bottom one, y the top one), which are nearest beyond the side's ends
        const auto fromSpheres = sqrt(multiplyAdd(across, across, ups * ups)) - swizzle<1, 2, 1, 2>(radii);
        return x(select(
            along < Zero<Float4>(), fromSpheres, select(along > sideLength, yyyy(fromSpheres), fromSide)
        ));
    }
}
