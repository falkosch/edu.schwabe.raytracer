#include "raytracing/geometry/forms/Goursat.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/quartic_curvature.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/tube_spans.h"

namespace raytracer
{
    Goursat::Goursat() noexcept = default;

    Goursat::Goursat(const Float hollowness) noexcept : geometry(hollowness)
    {
    }

    Goursat::~Goursat() = default;

    AxisAlignedBoundingBox Goursat::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const Goursat& goursat, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(goursat.geometry, msVertex);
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
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
        const auto lanes = crossings(rayCast, geometry, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void Goursat::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials Goursat::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        return boxFaceDifferentials(
            getBounding(), boxFaceOf(hit.msSurfaceNormal), quarticCurvature(hit.msVertex, geometry.hollowness)
        );
    }
}
