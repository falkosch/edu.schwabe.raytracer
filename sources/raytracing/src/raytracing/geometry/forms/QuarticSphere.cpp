#include "raytracing/geometry/forms/QuarticSphere.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/quartic_curvature.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/convex_span.h"

namespace raytracer
{
    QuarticSphere::QuarticSphere() noexcept = default;

    QuarticSphere::~QuarticSphere() = default;

    AxisAlignedBoundingBox QuarticSphere::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const QuarticSphere& sphere, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(sphere.geometry, msVertex);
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
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
            rayCast, crossings(rayCast.ray, geometry), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void QuarticSphere::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials QuarticSphere::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        return boxFaceDifferentials(
            getBounding(), boxFaceOf(hit.msSurfaceNormal), quarticCurvature(hit.msVertex, Zero<Float>())
        );
    }
}
