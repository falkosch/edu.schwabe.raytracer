#include "raytracing/geometry/forms/QuarticSphere.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/convex_span.h"

#include <numbers>

namespace raytracer
{
    namespace
    {
        // The least number to take a cube root of and to divide by, below those of rays whose directions are 10000 long
        const Float4 Nudge{static_cast<Float>(1e-20)};

        const Float4 Two{vectorization::Two<Float4>()};
        const Float4 Three{static_cast<Float>(3)};
        const Float4 Four{static_cast<Float>(4)};
        const Float4 Six{static_cast<Float>(6)};

        // The squared radius of the sphere around it, sqrt(3)
        constexpr auto SquaredOuterRadius = static_cast<Float>(std::numbers::sqrt3);

        // Before or after the lowest point: the entry and the exit
        const Float4 Sides{NegativeOne<Float>(), One<Float>(), NegativeOne<Float>(), One<Float>()};

        // the steps to a crossing before the last one, which is on the surface itself
        constexpr ASizeT Steps = 3;
    }

    QuarticSphere::QuarticSphere() noexcept = default;

    QuarticSphere::~QuarticSphere() = default;

    AxisAlignedBoundingBox QuarticSphere::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(oneW(NegativeOne<Float4>()), One<Float4>());
    }

    namespace
    {
        // Where a span function finds none: x > y
        const Float4 Miss{One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};

        // The span of the ray's line in the solid: where it enters it (x) and leaves it (y), x > y where it misses
        [[nodiscard]] Float4 quarticSphereSpan(const RayCast& rayCast) noexcept
        {
            // from where the ray comes nearest to the center
            const auto& direction = rayCast.ray.direction;
            const auto shift = closestApproach(rayCast.ray);
            const auto origin = point(rayCast.ray, shift);
            const auto squaredOrigin = origin * origin;
            if (x(dot3v(origin, origin)) >= SquaredOuterRadius)
            {
                return Miss;
            }

            // The quartic t^4 + 4 a t^3 + 6 b t^2 + 4 c t + ... along it, without t^3 from the distance -a on: its
            // lowest point there is the root of s^3 + 3 p s + q, the only one since it is convex (p isn't negative)
            const auto squaredDirection = direction * direction;
            const auto along = origin * direction;
            const auto perFourth = One<Float4>() / dot3v(squaredDirection, squaredDirection);
            const auto a = dot3v(along, squaredDirection) * perFourth;
            const auto b = dot3v(along, along) * perFourth;
            const auto c = dot3v(squaredOrigin, along) * perFourth;
            const auto p = max(negativeMultiplyAdd(a, a, b), Zero<Float4>());
            const auto q = negativeMultiplyAdd(a, multiplySub(Three, b, Two * a * a), c);
            const auto halfQ = Half<Float4>() * abs(q);
            const auto root = cbrt(max(halfQ + sqrt(multiplyAdd(halfQ, halfQ, p * p * p)), Nudge));
            const auto other = p / root;
            const auto s = -q / multiplyAdd(root, root, multiplyAdd(other, other, p));
            const auto lowest = s - a;
            const auto lowestPoint = multiplyAdd(direction, lowest, origin);
            const auto squaredLowest = lowestPoint * lowestPoint;
            const auto drop = (One<Float4>() - dot3v(squaredLowest, squaredLowest)) * perFourth;
            if (!(x(drop) > Zero<Float>()))
            {
                return Miss;
            }

            // From there it rises by w^2 (w^2 + 4 s w + 6 (p + s^2)) over the way w. A guess at where that reaches the
            // drop, without the w^3, then Halley's steps, each of which leaves about the cube of the error before it
            const auto cubic = Four * s * Sides;
            const auto square = Six * multiplyAdd(s, s, p);
            auto ways = sqrt(Two * drop / (square + sqrt(multiplyAdd(square, square, Four * drop))));
            for (auto step = Zero<ASizeT>(); step < Steps; ++step)
            {
                const auto rise = multiplyAdd(ways + cubic, ways, square);
                const auto value = multiplySub(rise * ways, ways, drop);
                const auto slope = ways * multiplyAdd(multiplyAdd(Four, ways, Three * cubic), ways, Two * square);
                const auto halfBend = multiplyAdd(multiplyAdd(Six, ways, Three * cubic), ways, square);
                ways = ways - value * slope / multiplySub(slope, slope, value * halfBend);
            }

            // a last step on the surface itself, whose values keep the digits that the coefficients lose
            const auto distances = multiplyAdd(ways, Sides, lowest);
            const auto pointX = multiplyAdd(xxxx(direction), distances, xxxx(origin));
            const auto pointY = multiplyAdd(yyyy(direction), distances, yyyy(origin));
            const auto pointZ = multiplyAdd(zzzz(direction), distances, zzzz(origin));
            const auto squaredX = pointX * pointX;
            const auto squaredY = pointY * pointY;
            const auto squaredZ = pointZ * pointZ;
            const auto value = multiplyAdd(
                squaredX, squaredX, multiplyAdd(squaredY, squaredY, multiplySub(squaredZ, squaredZ, One<Float4>()))
            );
            const auto slope = Four * Sides * multiplyAdd(
                squaredX * pointX, xxxx(direction),
                multiplyAdd(squaredY * pointY, yyyy(direction), squaredZ * pointZ * zzzz(direction))
            );
            const auto limit = Half<Float4>() * ways;
            ways = ways - clamp(value / (slope + Nudge), -limit, limit);
            return multiplyAdd(ways, Sides, lowest + shift);
        }
    }

    Float quarticSphereIntersection(const RayCast& rayCast, const Size2::ValueType originId) noexcept
    {
        return seenCrossing(rayCast, quarticSphereSpan(rayCast), originId).distance;
    }

    Float4 QuarticSphere::normalAt(const Float4& point) noexcept
    {
        return normalize3(zeroW(point * point * point));
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const QuarticSphere& sphere, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = QuarticSphere::normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, sphere.getBounding(), boxFaceOf(normal));
            intersectionOut.node = &sphere;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const QuarticSphere& sphere, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, sphere, intersectionOut);
            return d;
        }
    }

    Float QuarticSphere::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            quarticSphereIntersection(rayCast, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float QuarticSphere::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool QuarticSphere::isSolid() const noexcept
    {
        return true;
    }

    void QuarticSphere::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        addConvexSpan(
            rayCast, quarticSphereSpan(rayCast), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void QuarticSphere::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
