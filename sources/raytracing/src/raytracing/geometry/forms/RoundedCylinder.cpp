#include "raytracing/geometry/forms/RoundedCylinder.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/convex_span.h"
#include "raytracing/geometry/forms/cylinder_coordinates.h"

namespace raytracer
{
    RoundedCylinder::RoundedCylinder() noexcept = default;

    RoundedCylinder::RoundedCylinder(const Float radius, const Float rounding) noexcept : geometry(radius, rounding)
    {
    }

    RoundedCylinder::~RoundedCylinder() = default;

    AxisAlignedBoundingBox RoundedCylinder::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const RoundedCylinder& cylinder, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(cylinder.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto onCap = vectorization::abs(y(normal)) > Sin45<Float>();
            intersectionOut.texCoords =
                onCap ? cylinderCapCoordinates(msVertex, normal, Float4(cylinder.geometry.radius))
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
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
            rayCast, crossings(rayCast.ray, geometry), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(),
            Zero<UInt_32>(), spansOut
        );
    }

    void RoundedCylinder::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials RoundedCylinder::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        const auto& normal = hit.msSurfaceNormal;
        const auto lean = vectorization::abs(y(normal));
        // the caps are flat, the side straight up, the rims between them turn by the rounding too
        const auto onRim = lean > Epsilon<Float>() && lean < One<Float>() - Epsilon<Float>();
        const auto curvature = Half<Float>()
            * (curvatureAroundAxis(hit.msVertex, normal) + (onRim ? One<Float>() / geometry.rounding : Zero<Float>()));
        auto differentials = lean > Sin45<Float>() ? cylinderCapDifferentials(normal, geometry.radius)
                                                   : cylinderSideDifferentials(hit.msVertex, Zero<Float>());
        differentials.curvature = curvature;
        return differentials;
    }
}
