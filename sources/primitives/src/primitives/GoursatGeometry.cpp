#include "primitives/GoursatGeometry.h"
#include "../stdafx.h"

#include "primitives/DepressedQuartic.h"
#include "primitives/closest_approach.h"
#include "primitives/tube_crossing.h"

#include <cassert>
#include <cmath>

namespace primitives
{
    namespace
    {
        const Float4 Two{vectorization::Two<Float4>()};
        const Float4 Three{static_cast<Float>(3)};
        const Float4 Four{static_cast<Float>(4)};
        const Float4 Six{static_cast<Float>(6)};
    }

    GoursatGeometry::GoursatGeometry() noexcept : GoursatGeometry(static_cast<Float>(0.45))
    {
    }

    GoursatGeometry::GoursatGeometry(const Float hollownessIn) noexcept
        : hollowness(vectorization::clamp(hollownessIn, MinHollowness, MaxHollowness))
    {
        assert(hollownessIn >= MinHollowness && hollownessIn <= MaxHollowness);
        // it reaches farthest along an axis where the other squares are the sphere's center, or 0 if that is negative
        squaredRadius =
            sqr(One<Float>() - hollowness) + vectorization::Two<Float>() * sqr(min(hollowness, Zero<Float>()));
        // farthest out along a diagonal, where the squares have the largest sum
        squaredOuterRadius = static_cast<Float>(3) * hollowness + std::sqrt(static_cast<Float>(3) * squaredRadius);
        halfThickness = Half<Float>()
            - Half<Float>() * std::sqrt(max(vectorization::Two<Float>() * hollowness - One<Float>(), Zero<Float>()));
    }

    AxisAlignedBoundingBox bounding(const GoursatGeometry&) noexcept
    {
        return AxisAlignedBoundingBox(oneW(NegativeOne<Float4>()), One<Float4>());
    }

    Float8 crossings(
        const RayCast& rayCast, const GoursatGeometry& goursat, const Size2::ValueType originId, Float& startOut
    ) noexcept
    {
        startOut = Zero<Float>();
        // per unit, from where the ray comes nearest to the center
        const auto perLength = rlength3v(rayCast.ray.direction);
        const auto direction = rayCast.ray.direction * perLength;
        const auto shift = closestApproach(rayCast.ray);
        const auto origin = point(rayCast.ray, shift);
        const auto squaredOrigin = origin * origin;
        const auto squaredDistance = dot3v(origin, origin);
        if (x(squaredDistance) >= goursat.squaredOuterRadius)
        {
            return Infinity<Float8>();
        }

        // the surface's function at 4 distances, and its slope along the ray
        const auto hollowness = Float4(goursat.hollowness);
        const auto pointsAt = [&](const Float4& distances, Float4& pointX, Float4& pointY, Float4& pointZ)
        {
            pointX = multiplyAdd(xxxx(direction), distances, xxxx(origin));
            pointY = multiplyAdd(yyyy(direction), distances, yyyy(origin));
            pointZ = multiplyAdd(zzzz(direction), distances, zzzz(origin));
        };
        const auto valueOf = [&](const Float4& beyondX, const Float4& beyondY, const Float4& beyondZ)
        {
            return multiplyAdd(
                beyondX, beyondX,
                multiplyAdd(beyondY, beyondY, multiplySub(beyondZ, beyondZ, Float4(goursat.squaredRadius)))
            );
        };
        const auto valueAt = [&](const Float4& distances)
        {
            Float4 pointX, pointY, pointZ;
            pointsAt(distances, pointX, pointY, pointZ);
            return valueOf(
                multiplySub(pointX, pointX, hollowness), multiplySub(pointY, pointY, hollowness),
                multiplySub(pointZ, pointZ, hollowness)
            );
        };

        // It is the quartic t^4 + 4 a t^3 + 6 b t^2 + 4 c t + ..., without t^3 from the distance -a on
        const auto squaredDirection = direction * direction;
        const auto along = origin * direction;
        const auto perFourth = One<Float4>() / dot3v(squaredDirection, squaredDirection);
        const auto a = dot3v(along, squaredDirection) * perFourth;
        const auto b = (dot3v(along, along) - hollowness / Three) * perFourth;
        const auto c = (dot3v(squaredOrigin, along) - hollowness * dot3v(origin, direction)) * perFourth;
        const DepressedQuartic quartic{
            Six * negativeMultiplyAdd(a, a, b),
            Four * negativeMultiplyAdd(a, multiplySub(Three, b, Two * a * a), c), valueAt(-a) * perFourth
        };
        const auto extrema = quartic.extrema();
        const auto reach = abs(a) + sqrt(Float4(goursat.squaredOuterRadius) - squaredDistance);
        const auto crossings = quartic.crossings(extrema, valueAt(extrema.distances - a) * perFourth, reach);
        if (crossings.empty())
        {
            return Infinity<Float8>();
        }

        // a last step on the surface itself
        Float4 pointX, pointY, pointZ;
        pointsAt(crossings.distances() - a, pointX, pointY, pointZ);
        const auto beyondX = multiplySub(pointX, pointX, hollowness);
        const auto beyondY = multiplySub(pointY, pointY, hollowness);
        const auto beyondZ = multiplySub(pointZ, pointZ, hollowness);
        const auto slopes = Four * multiplyAdd(
            beyondX * pointX, xxxx(direction),
            multiplyAdd(beyondY * pointY, yyyy(direction), beyondZ * pointZ * zzzz(direction))
        );
        const auto refined = crossings.refined(valueOf(beyondX, beyondY, beyondZ), slopes) - a;
        const auto lanes = Float8(multiplyAdd(refined, perLength, shift), Infinity<Float4>());
        if (selfOcclusion(rayCast, originId))
        {
            const auto leaving = dot3(normalAt(goursat, rayCast.ray.origin), direction) > Zero<Float>();
            startOut = ownTubeCrossing(lanes, leaving, goursat.halfThickness * x(perLength));
        }
        return lanes;
    }

    Float nearestIntersection(
        const RayCast& rayCast, const GoursatGeometry& goursat, const Size2::ValueType originId
    ) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = crossings(rayCast, goursat, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 normalAt(const GoursatGeometry& goursat, const Float4& point) noexcept
    {
        return normalize3(zeroW(point * multiplySub(point, point, Float4(goursat.hollowness))));
    }

    Float signedDistance(const GoursatGeometry& goursat, const Float4& point) noexcept
    {
        // The function's gradient is 4 (x (x^2 - h), ...) with the hollowness h: in the box from -1 to 1 each
        // component is greatest at the box's face, 1 - h, or for h > 0 where x^2 = h / 3, and the gradient at most
        // sqrt(3) times as long. The way from a point in the box to the surface's nearest point stays in the box, so
        // the function per that slope doesn't exceed the distance; a point beyond the box is no nearer to the solid
        // than the box's nearest point is, and no nearer than the box.
        const auto hollowness = goursat.hollowness;
        const auto within = max(hollowness, Zero<Float>());
        const auto steepest = static_cast<Float>(4) * vectorization::sqrt(static_cast<Float>(3))
            * max(
                One<Float>() - hollowness,
                static_cast<Float>(2.0 / 3.0) * within * vectorization::sqrt(within / static_cast<Float>(3))
            );
        const auto position = zeroW(point);
        const auto inBox = clamp(position, NegativeOne<Float4>(), One<Float4>());
        const auto beyond = multiplySub(inBox, inBox, Float4(hollowness));
        const auto bound = (dot3v(beyond, beyond) - Float4(goursat.squaredRadius)) / Float4(steepest);
        const auto fromBox = length3v(position - inBox);
        return x(select(fromBox > Zero<Float4>(), max(bound, fromBox), bound));
    }
}
