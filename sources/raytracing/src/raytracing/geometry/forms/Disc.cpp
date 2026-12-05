#include "raytracing/geometry/forms/Disc.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The face of the disc the ray hits: the side it comes from (a front face, its outward normal towards the ray),
        // or where front faces are culled the side it leaves through (a back face)
        Float4 discFaceNormal(const RayCast& rayCast) noexcept
        {
            const auto fromAbove = yyyy(rayCast.ray.direction) < Zero<Float4>();
            return select(fromAbove ^ frontfaceCulledv(rayCast), OneY<Float4>(), -OneY<Float4>());
        }
    }

    Disc::Disc() noexcept = default;

    Disc::~Disc() = default;

    AxisAlignedBoundingBox Disc::getBounding() const noexcept
    {
        return AxisAlignedBoundingBox(
            Float4(NegativeOne<Float>(), Zero<Float>(), NegativeOne<Float>(), One<Float>()),
            Float4(One<Float>(), Zero<Float>(), One<Float>(), One<Float>())
        );
    }

    ASizeT Disc::getFaceCount() const noexcept
    {
        return One<ASizeT>();
    }

    Float discIntersection(const RayCast& rayCast, const Size2::ValueType originId) noexcept
    {
        const auto& direction = rayCast.ray.direction;
        // where front and back faces are culled, nothing of it shows
        if (selfOcclusion(rayCast, originId) || (frontfaceCulled(rayCast) && backfaceCulled(rayCast))
            || !(vectorization::abs(y(direction)) > Zero<Float>()))
        {
            return rayCast.maxDistance;
        }
        const auto t = -yyyy(rayCast.ray.origin) / yyyy(direction);
        // within the radius: the hit's distance from the axis
        const auto radial =
            multiplyAdd(direction, t, rayCast.ray.origin) * Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
        const auto hits = (t > Zero<Float4>()) & ~outOfReach(rayCast, t) & (dot3v(radial, radial) <= One<Float4>());
        return x(select(hits, t, Float4(rayCast.maxDistance)));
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
            const auto normal = discFaceNormal(rayCast);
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
            discIntersection(rayCast, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float Disc::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            discIntersection(rayCast, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }
}
