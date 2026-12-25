#include "raytracing/geometry/forms/RoundBox.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/convex_span.h"

namespace raytracer
{
    RoundBox::RoundBox() noexcept = default;

    RoundBox::RoundBox(const Float3& halfExtents, const Float radius) noexcept : geometry(halfExtents, radius)
    {
    }

    RoundBox::~RoundBox() = default;

    AxisAlignedBoundingBox RoundBox::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const RoundBox& box, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(box.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, box.getBounding(), boxFaceOf(normal));
            intersectionOut.node = &box;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const RoundBox& box, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, box, intersectionOut);
            return d;
        }
    }

    Float RoundBox::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float RoundBox::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool RoundBox::isSolid() const noexcept
    {
        return true;
    }

    void RoundBox::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        addConvexSpan(
            rayCast, crossings(rayCast.ray, geometry), reinterpret_cast<ASizeT>(this), Zero<UInt_32>(), Zero<UInt_32>(),
            spansOut
        );
    }

    void RoundBox::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials RoundBox::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // beyond the core along one axis on a face, two on an edge, a quarter of a cylinder, three on a corner, a part
        // of a sphere
        const auto beyond = static_cast<UInt_32>(isNegative(geometry.core < abs(zeroW(hit.msVertex)))) & 7u;
        const auto axes = max(std::popcount(beyond), One<int>()) - One<int>();
        return boxFaceDifferentials(
            getBounding(), boxFaceOf(hit.msSurfaceNormal), Half<Float>() * static_cast<Float>(axes) / geometry.radius
        );
    }
}
