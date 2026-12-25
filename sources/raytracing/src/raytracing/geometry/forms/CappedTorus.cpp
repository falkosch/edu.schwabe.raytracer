#include "raytracing/geometry/forms/CappedTorus.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/tube_coordinates.h"
#include "raytracing/geometry/forms/tube_spans.h"

namespace raytracer
{
    CappedTorus::CappedTorus() noexcept = default;

    CappedTorus::CappedTorus(const Float tubeRadius, const Float halfAngle) noexcept : geometry(tubeRadius, halfAngle)
    {
    }

    CappedTorus::~CappedTorus() = default;

    AxisAlignedBoundingBox CappedTorus::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        // The way along the tube from one end to the other, per the whole: along its center between the ends, as far as
        // that has turned, and around the spheres beyond them, as far as the normal leans along the tube
        Float4 alongCappedTorus(const CappedTorusGeometry& torus, const Float4& angles) noexcept
        {
            const Float4 radii(torus.majorRadius(), Zero<Float>(), torus.tubeRadius, Zero<Float>());
            const Float4 ends(torus.halfAngle, Zero<Float>(), Half<Float>() * Pi<Float>(), Zero<Float>());
            return multiplyAdd(Half<Float4>(), dot3v(angles, radii) / dot3v(ends, radii), Half<Float4>());
        }

        void surfaceAt(
            const Float d, const RayCast& rayCast, const CappedTorus& torus, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(torus.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, outwardsAt(torus.geometry, msVertex));
            intersectionOut.texCoords = tubeCoordinates(alongCappedTorus(torus.geometry, angles), angles);
            intersectionOut.node = &torus;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const CappedTorus& torus, FacetIntersection& intersectionOut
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

    Float CappedTorus::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float CappedTorus::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool CappedTorus::isSolid() const noexcept
    {
        return true;
    }

    void CappedTorus::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto start = Zero<Float>();
        const auto lanes = crossings(rayCast, geometry, reinterpret_cast<ASizeT>(this), start);
        addTubeSpans(rayCast, lanes, start, spansOut);
    }

    void CappedTorus::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials CappedTorus::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        const auto outwards = outwardsAt(geometry, hit.msVertex);
        // beyond an end the point lies ahead of the plane through it and the axis: outwards is the end's there
        const auto along = multiplySub(xxxx(outwards), zzzz(hit.msVertex), zzzz(outwards) * xxxx(hit.msVertex));
        const auto atEnd = x(abs(along)) > Epsilon<Float>() * static_cast<Float>(16);
        // u from -1 / 2 to 1 / 2 over the whole way: the arc and a quarter of a turn on each end (alongCappedTorus)
        const auto whole =
            geometry.halfAngle * geometry.majorRadius() + Half<Float>() * Pi<Float>() * geometry.tubeRadius;
        return tubeDifferentials(
            hit.msSurfaceNormal, outwards, geometry.tubeRadius, geometry.majorRadius(), Half<Float>() / whole, atEnd
        );
    }
}
