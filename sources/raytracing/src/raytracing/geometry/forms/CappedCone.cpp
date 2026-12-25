#include "raytracing/geometry/forms/CappedCone.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/convex_span.h"
#include "raytracing/geometry/forms/cylinder_coordinates.h"

namespace raytracer
{
    CappedCone::CappedCone() noexcept = default;

    CappedCone::CappedCone(const Float bottomRadius, const Float topRadius) noexcept
        : geometry(bottomRadius, topRadius)
    {
    }

    CappedCone::~CappedCone() = default;

    AxisAlignedBoundingBox CappedCone::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    ASizeT CappedCone::getFaceCount() const noexcept
    {
        return ASizeT{3};
    }

    namespace
    {
        void surfaceAt(
            const CappedCone::Hit& hit, const RayCast& rayCast, const CappedCone& cone,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, hit.distance);
            const auto normal = normalAt(cone.geometry, msVertex, hit.surface);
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
                const auto radius =
                    hit.surface == CappedCone::Top ? cone.geometry.topRadius : cone.geometry.bottomRadius;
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
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
        const auto [span, entrySurface, exitSurface] = crossings(rayCast.ray, geometry);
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

    SurfaceDifferentials CappedCone::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // the caps' normals are the axis's exactly, no side's is
        const auto height = y(hit.msSurfaceNormal);
        if (vectorization::abs(height) >= One<Float>())
        {
            return cylinderCapDifferentials(
                hit.msSurfaceNormal, height > Zero<Float>() ? geometry.topRadius : geometry.bottomRadius
            );
        }
        // straight up the side
        return cylinderSideDifferentials(
            hit.msVertex, Half<Float>() * curvatureAroundAxis(hit.msVertex, hit.msSurfaceNormal)
        );
    }
}
