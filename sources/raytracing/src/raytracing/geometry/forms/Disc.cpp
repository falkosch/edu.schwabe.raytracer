#include "raytracing/geometry/forms/Disc.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/cylinder_coordinates.h"

namespace raytracer
{
    Disc::Disc() noexcept = default;

    Disc::~Disc() = default;

    AxisAlignedBoundingBox Disc::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    ASizeT Disc::getFaceCount() const noexcept
    {
        return One<ASizeT>();
    }

    namespace
    {
        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Disc& disc, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            const auto msVertex = blend<false, true, false, false>(point(rayCast.ray, d), Zero<Float4>());
            const auto normal = normalAt(disc.geometry, rayCast);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            // as the box's top face (-z up) and bottom face (+z up)
            const auto coordinates = Half<Float4>()
                * (One<Float4>() + blend<false, true, false, false>(xxxx(msVertex), -yyyy(normal) * zzzz(msVertex)));
            intersectionOut.texCoords = blend<false, false, true, true>(coordinates, OneW<Float4>());
            intersectionOut.node = &disc;
            return d;
        }
    }

    Float Disc::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Disc::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    SurfaceDifferentials Disc::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        return cylinderCapDifferentials(hit.msSurfaceNormal, One<Float>());
    }
}
