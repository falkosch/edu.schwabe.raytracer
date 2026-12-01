#include "raytracing/geometry/forms/CappedCone.h"
#include "../../../stdafx.h"

#include <cassert>

namespace raytracer
{
    CappedCone::CappedCone() : CappedCone(One<Float>(), Zero<Float>())
    {
    }

    CappedCone::CappedCone(const Float bottomRadiusIn, const Float topRadiusIn)
        : bottomRadius(bottomRadiusIn), topRadius(topRadiusIn)
    {
        assert(bottomRadius >= Zero<Float>() && topRadius >= Zero<Float>() && bottomRadius + topRadius > Zero<Float>());
    }

    CappedCone::~CappedCone() = default;

    AxisAlignedBoundingBox CappedCone::getBounding() const
    {
        const auto radius = max(bottomRadius, topRadius);
        return AxisAlignedBoundingBox(Float4(-radius, -1.f, -radius, 1.f), Float4(radius, 1.f, radius, 1.f));
    }

    ASizeT CappedCone::getFaceCount() const
    {
        return ASizeT{3};
    }

    CappedCone::Hit cappedConeIntersection(
        const RayCast& rayCast, const Float bottomRadius, const Float topRadius, const Size2::ValueType originId
    ) noexcept
    {
        const auto& origin = rayCast.ray.origin;
        const auto& direction = rayCast.ray.direction;

        // The side: x^2 + z^2 = w^2 with the radius w = m + k y between the caps. Along the ray, (x, w, z) runs from
        // (ox, m + k oy, oz) along (dx, k dy, dz): the quadratic a t^2 + 2 b t + c of the signature (+, -, +), its
        // coefficients broadcast
        const auto m = Float4(Half<Float>() * (bottomRadius + topRadius));
        const auto k = Float4(Half<Float>() * (topRadius - bottomRadius));
        const auto slopes = blend<false, true, false, false>(
            Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()), k
        );
        const auto signature = Float4(One<Float>(), NegativeOne<Float>(), One<Float>(), Zero<Float>());
        const auto along = direction * slopes;
        const auto from = multiplyAdd(origin, slopes, blend<false, true, false, false>(Zero<Float4>(), m));
        const auto a = dot3v(along * signature, along);
        const auto b = dot3v(from * signature, along);
        const auto c = dot3v(from * signature, from);
        const auto discriminant = b * b - a * c;
        const auto root = sqrt(max(discriminant, Zero<Float4>()));
        const auto q = -(b + select(b < Zero<Float4>(), -root, root));

        // The four candidates in lanes: the side's roots (q / a and c / q), the bottom cap (y = -1), the top cap
        // (y = 1); a lane without a crossing (no roots, a ray along the caps' planes) lies behind the ray, where no
        // candidate counts. A ray along a generator line of the cone (a = 0, rare) meets it once, at -c / 2b.
        const auto heights = Float4(Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), One<Float>());
        const auto capLanes = heights != Zero<Float4>();
        auto numerators = select(capLanes, heights - yyyy(origin), blend<false, true, false, false>(q, c));
        auto divisors = select(capLanes, yyyy(direction), blend<false, true, false, false>(a, q));
        auto sideCrosses = discriminant >= Zero<Float4>();
        if (!(vectorization::abs(x(a)) > 1e-12f))
        {
            const auto firstLane = Float4(One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()) != Zero<Float4>();
            numerators = select(capLanes, numerators, -c);
            divisors = select(capLanes, divisors, b + b);
            sideCrosses = firstLane;
        }
        const auto crosses = (divisors != Zero<Float4>()) & (capLanes | sideCrosses);
        const auto t = select(crosses, numerators / divisors, NegativeOne<Float4>());

        // the points there and the radii (the side's along its slope, the caps'): on the side between the caps on the
        // nappe of positive radii, on a cap within its radius
        const auto pointsX = multiplyAdd(t, xxxx(direction), xxxx(origin));
        const auto pointsY = multiplyAdd(t, yyyy(direction), yyyy(origin));
        const auto pointsZ = multiplyAdd(t, zzzz(direction), zzzz(origin));
        const auto radii = select(
            capLanes, Float4(Zero<Float>(), Zero<Float>(), bottomRadius, topRadius), multiplyAdd(k, pointsY, m)
        );
        const auto onSide = (abs(pointsY) <= One<Float4>()) & (radii >= Zero<Float4>());
        const auto onCap = multiplyAdd(pointsX, pointsX, pointsZ * pointsZ) <= radii * radii;
        const auto onSurface = (capLanes & onCap) | (~capLanes & onSide);

        // the ray against the outward normal, a front face where it enters, a back face where it leaves: on the side
        // the quadratic's slope a t + b (the gradient along the ray), on the caps -dy and +dy
        const auto facing = select(capLanes, yyyy(direction) * heights, multiplyAdd(a, t, b));
        const auto front = (facing < Zero<Float4>()) & ~frontfaceCulledv(rayCast);
        const auto back = (facing > Zero<Float4>()) & ~backfaceCulledv(rayCast);
        // in front of the ray and within reach, not within the epsilon of its start where it starts on the cone
        const auto selfOccluded =
            select(selfOcclusion(rayCast, originId), t, Infinity<Float4>()) < Epsilon<Float4>();
        // (t is never NaN here: lanes without a crossing hold -1)
        const auto seen =
            onSurface & (front | back) & (t > Zero<Float4>()) & (t < Float4(rayCast.maxDistance)) & ~selfOccluded;

        // the nearest, its lane its surface
        const auto distances = select(seen, t, Infinity<Float4>());
        const auto nearest = minv(distances);
        if (!(x(nearest) < rayCast.maxDistance))
        {
            return {rayCast.maxDistance, Zero<ASizeT>()};
        }
        return {x(nearest), highestLane(isNegative(distances == nearest))};
    }

    Float4 CappedCone::normalAt(const Float4& point, const ASizeT surface) const noexcept
    {
        // the side's gradient (x, -k w, z) with the radius w = m + k y, the caps' -y and +y
        const auto m = Float4(Half<Float>() * (bottomRadius + topRadius));
        const auto k = Float4(Half<Float>() * (topRadius - bottomRadius));
        const auto gradient = blend<false, true, false, false>(zeroW(point), -k * multiplyAdd(k, yyyy(point), m));
        const auto capNormal = select(surface == Bottom, -OneY<Float4>(), OneY<Float4>());
        return select(surface >= Bottom, capNormal, normalize3(gradient));
    }

    Float computeFacetIntersection(
        const CappedCone::Hit& hit, const RayCast& rayCast, const CappedCone& cone, FacetIntersection& intersectionOut
    )
    {
        if (outOfReach(rayCast, hit.distance))
        {
            return rayCast.maxDistance;
        }
        const auto msVertex = point(rayCast.ray, hit.distance);
        const auto normal = cone.normalAt(msVertex, hit.surface);
        intersectionOut.msVertex = msVertex;
        intersectionOut.msSurfaceNormal = normal;
        intersectionOut.vertex = msVertex;
        intersectionOut.surfaceNormal = normal;
        intersectionOut.smoothedNormal = normal;

        // a cap's: its radius, as the box's top face (-z up) and bottom face (+z up)
        const auto onCapSurface = hit.surface >= CappedCone::Bottom;
        const auto capNormal = yyyy(normal);
        const auto capRadius = max(
            select(hit.surface == CappedCone::Top, Float4(cone.topRadius), Float4(cone.bottomRadius)), Epsilon<Float4>()
        );
        const auto onCap =
            One<Float4>() + blend<false, true, false, false>(xxxx(msVertex), -capNormal * zzzz(msVertex)) / capRadius;
        // the side's: cylindrical, the azimuth from -z towards +x (the angle of the point (-z, x)), up the axis
        const auto azimuths = atan2(-zzzz(msVertex), xxxx(msVertex));
        const auto onSide = blend<false, true, false, false>(
            (azimuths + Float4(Pi<Float>())) * Float4(ReciprocalPi<Float>()), One<Float4>() + yyyy(msVertex)
        );
        const auto coordinates = Half<Float4>() * select(onCapSurface, onCap, onSide);
        intersectionOut.texCoords = blend<false, false, true, true>(coordinates, OneW<Float4>());
        intersectionOut.node = &cone;
        return hit.distance;
    }

    Float CappedCone::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const
    {
        return computeFacetIntersection(
            cappedConeIntersection(rayCast, bottomRadius, topRadius, reinterpret_cast<ASizeT>(this)), rayCast, *this,
            intersectionOut
        );
    }

    Float CappedCone::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }
}
