#include "raytracing/geometry/forms/RoundCone.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/cylinder_coordinates.h"
#include "raytracing/geometry/forms/convex_span.h"

namespace raytracer
{
    RoundCone::RoundCone() noexcept = default;

    RoundCone::RoundCone(const Float bottomRadius, const Float topRadius) noexcept : geometry(bottomRadius, topRadius)
    {
    }

    RoundCone::~RoundCone() = default;

    AxisAlignedBoundingBox RoundCone::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};

        // u around the axis, v the way along the meridian: around the bottom sphere up to the side, up the side, around
        // the top sphere, as far as the normal has turned and the center of the sphere at the point has risen
        Float4 roundConeCoordinates(const RoundConeGeometry& cone, const Float4& point, const Float4& normal) noexcept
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
            const auto risen = (centerAt(cone, point) - xxxx(cone.centers)) * wwww(cone.meridian);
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
            const auto normal = normalAt(cone.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = roundConeCoordinates(cone.geometry, msVertex, normal);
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
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
            rayCast, crossings(rayCast.ray, geometry), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void RoundCone::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials RoundCone::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        const auto& normal = hit.msSurfaceNormal;
        // the sphere that touches the surface here from inside: the surface curves around the axis by its radius, and
        // beyond the side along the meridian too, being that sphere
        const auto fromCenter = zeroW(hit.msVertex) - OneY<Float4>() * centerAt(geometry, hit.msVertex);
        const auto perRadius = One<Float>() / max(length3(fromCenter), Epsilon<Float>());
        const auto height = y(hit.msVertex);
        const auto onSide = height > x(geometry.sideHeights) && height < y(geometry.sideHeights);
        // v along the meridian, upwards: across the normal, away from the axis where it points down
        const auto across = normal * Across;
        const auto sine = max(length3v(across), Epsilon<Float4>());
        const auto upwards = OneY<Float4>() * sine - across * yyyy(normal) / sine;
        return {
            aroundAxisGradient(hit.msVertex), upwards / zzzz(geometry.meridian),
            onSide ? Half<Float>() * perRadius : perRadius
        };
    }
}
