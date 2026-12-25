#include "raytracing/geometry/forms/Link.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/tube_coordinates.h"
#include "raytracing/geometry/forms/tube_spans.h"

namespace raytracer
{
    namespace
    {
        const Float4 SignBit{NegativeZero<Float4>()};
    }

    Link::Link() noexcept = default;

    Link::Link(const Float halfWidth, const Float tubeRadius) noexcept : geometry(halfWidth, tubeRadius)
    {
    }

    Link::~Link() = default;

    AxisAlignedBoundingBox Link::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    namespace
    {
        // The way along the tube's center, per the whole, from the middle of the straight part towards +z over -x, the
        // one towards -z (0.5) and +x: along the straight parts, and around the half circles as far as it has turned
        Float4 alongLink(const LinkGeometry& link, const Float4& point, const Float4& angles) noexcept
        {
            const auto length = Float4(link.halfLength());
            const auto halfCircle = Float4(link.majorRadius() * Pi<Float>());
            const auto half = multiplyAdd(Two<Float4>(), length, halfCircle);
            const auto line = clamp(xxxx(point), length ^ SignBit, length);
            const auto turned = xxxx(angles) * Float4(link.majorRadius());
            const auto behind = (zzzz(point) > Zero<Float4>()) & (abs(xxxx(point)) < length);
            const auto way = blendMasked(turned + line, (half | (line & SignBit)) - line, behind);
            return multiplyAdd(Half<Float4>(), way / half, Half<Float4>());
        }

        void surfaceAt(
            const Float d, const RayCast& rayCast, const Link& link, FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, d);
            const auto normal = normalAt(link.geometry, msVertex);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            const auto angles = tubeAngles(normal, outwardsAt(link.geometry, msVertex));
            intersectionOut.texCoords = tubeCoordinates(alongLink(link.geometry, msVertex, angles), angles);
            intersectionOut.node = &link;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const Float d, const RayCast& rayCast, const Link& link, FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, d))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(d, rayCast, link, intersectionOut);
            return d;
        }
    }

    Float Link::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Link::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool Link::isSolid() const noexcept
    {
        return true;
    }

    void Link::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        auto torusLanes = Infinity<Float8>();
        auto lineLanes = Infinity<Float8>();
        auto start = Zero<Float>();
        crossings(rayCast, geometry, reinterpret_cast<ASizeT>(this), torusLanes, lineLanes, start);
        addTubeSpans(rayCast, torusLanes, lineLanes, start, spansOut);
    }

    void Link::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(bound.distance, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials Link::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // u over the straight parts and the half circles (alongLink)
        const auto length = geometry.halfLength();
        const auto half = Two<Float>() * length + geometry.majorRadius() * Pi<Float>();
        const auto straight = vectorization::abs(x(hit.msVertex)) < length;
        return tubeDifferentials(
            hit.msSurfaceNormal, outwardsAt(geometry, hit.msVertex), geometry.tubeRadius,
            straight ? Infinity<Float>() : geometry.majorRadius(), Half<Float>() / half
        );
    }
}
