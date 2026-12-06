#include "raytracing/geometry/forms/Goursat.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/DepressedQuartic.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/closest_approach.h"
#include "raytracing/geometry/forms/tube_crossing.h"
#include "raytracing/geometry/forms/tube_spans.h"

#include <cassert>
#include <cmath>

namespace raytracer
{
    namespace
    {
        const Float4 Two{vectorization::Two<Float4>()};
        const Float4 Three{static_cast<Float>(3)};
        const Float4 Four{static_cast<Float>(4)};
        const Float4 Six{static_cast<Float>(6)};
    }

    Goursat::Goursat() noexcept : Goursat(static_cast<Float>(0.45))
    {
    }

    Goursat::Goursat(const Float hollownessIn) noexcept : hollowness(clamp(hollownessIn, MinHollowness, MaxHollowness))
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

    Goursat::~Goursat() = default;

    AxisAlignedBoundingBox Goursat::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(oneW(NegativeOne<Float4>()), One<Float4>());
    }

    namespace
    {
        // The crossings of the ray's line with the solid (as tube_crossing.h has them, positive infinity where there
        // are none) and where the ray starts (ownTubeCrossing: its own crossing where it starts on the solid, else 0)
        [[nodiscard]] Float8 goursatLanes(
            const RayCast& rayCast, const Goursat& goursat, const Size2::ValueType originId, Float& startOut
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
                const auto leaving = dot3(goursat.normalAt(rayCast.ray.origin), direction) > Zero<Float>();
                startOut = ownTubeCrossing(lanes, leaving, goursat.halfThickness * x(perLength));
            }
            return lanes;
        }
    }

    Float goursatIntersection(const RayCast& rayCast, const Goursat& goursat, const Size2::ValueType originId) noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = goursatLanes(rayCast, goursat, originId, start);
        return tubeDistance(rayCast, nearestTubeCrossing(rayCast, lanes, start));
    }

    Float4 Goursat::normalAt(const Float4& point) const noexcept
    {
        return normalize3(zeroW(point * multiplySub(point, point, Float4(hollowness))));
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const Goursat& goursat, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = goursat.normalAt(msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, goursat.getBounding(), boxFaceOf(normal));
            intersectionOut.node = &goursat;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Goursat& goursat, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, goursat, intersectionOut);
            return d;
        }
    }

    Float Goursat::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            goursatIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Goursat::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Goursat::isSolid() const noexcept
    {
        return true;
    }

    void Goursat::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = goursatLanes(rayCast, *this, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void Goursat::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }
}
