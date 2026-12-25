#include "raytracing/geometry/forms/TruncatedPyramid.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/convex_span.h"

namespace raytracer
{
    TruncatedPyramid::TruncatedPyramid() noexcept = default;

    TruncatedPyramid::TruncatedPyramid(const Float2& bottomHalfSize, const Float2& topHalfSize) noexcept
        : geometry(bottomHalfSize, topHalfSize)
    {
    }

    TruncatedPyramid::~TruncatedPyramid() = default;

    AxisAlignedBoundingBox TruncatedPyramid::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    ASizeT TruncatedPyramid::getFaceCount() const noexcept
    {
        return PlaneCount;
    }

    namespace
    {
        void surfaceAt(
            const TruncatedPyramid::Hit& hit, const RayCast& rayCast, const TruncatedPyramid& pyramid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, hit.distance);
            const auto normal = zeroW(pyramid.geometry.planes[hit.plane]);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;

            // the planes in the order of the box's faces, their face's axis that of its plane
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, pyramid.getBounding(), hit.plane);
            intersectionOut.node = &pyramid;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const TruncatedPyramid::Hit& hit, const RayCast& rayCast, const TruncatedPyramid& pyramid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, hit.distance))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(hit, rayCast, pyramid, intersectionOut);
            return hit.distance;
        }
    }

    Float TruncatedPyramid::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float TruncatedPyramid::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool TruncatedPyramid::isSolid() const noexcept
    {
        return true;
    }

    void TruncatedPyramid::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        const auto [span, entryPlane, exitPlane] = crossings(rayCast.ray, geometry);
        addConvexSpan(
            rayCast, span, reinterpret_cast<ASizeT>(this), static_cast<UInt_32>(entryPlane),
            static_cast<UInt_32>(exitPlane), spansOut
        );
    }

    void TruncatedPyramid::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(Hit{bound.distance, bound.surface}, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials TruncatedPyramid::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // the plane whose normal is the hit's (the lanes past the planes have none)
        const auto plane = argmax(dot(geometry.laneNormals, convert<Float3>(hit.msSurfaceNormal)));
        return boxFaceDifferentials(getBounding(), plane);
    }
}
