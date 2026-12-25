#include "raytracing/geometry/forms/Torus.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/tube_coordinates.h"
#include "raytracing/geometry/forms/tube_spans.h"

namespace raytracer
{
    namespace
    {
        // The directions across the axis
        const Float4 Across{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()};
    }

    Torus::Torus() noexcept = default;

    Torus::Torus(const Float tubeRadius) noexcept : geometry(tubeRadius)
    {
    }

    Torus::~Torus() = default;

    AxisAlignedBoundingBox Torus::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        void surfaceAt(
            const Float d, const RayCast& rayCast, const Torus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(torus.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, normalize3(msVertex * Across));
            const auto turned = multiplyAdd(angles, Half<Float4>() * Float4(ReciprocalPi<Float>()), Half<Float4>());
            intersectionOut.texCoords = tubeCoordinates(xxxx(turned), angles);
            intersectionOut.node = &torus;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Torus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, torus, intersectionOut);
            return d;
        }
    }

    Float Torus::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Torus::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Torus::isSolid() const noexcept
    {
        return true;
    }

    void Torus::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = crossings(rayCast, geometry, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void Torus::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials Torus::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // u over the full turn
        return tubeDifferentials(
            hit.msSurfaceNormal, normalize3(hit.msVertex * Across), geometry.tubeRadius, geometry.majorRadius(),
            Half<Float>() * ReciprocalPi<Float>() / geometry.majorRadius()
        );
    }
}
