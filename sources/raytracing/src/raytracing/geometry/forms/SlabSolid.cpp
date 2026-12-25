#include "raytracing/geometry/forms/SlabSolid.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/convex_span.h"

#include <span>

namespace raytracer
{
    namespace
    {
        // A face whose normal is nearer to the y axis is a top or bottom face to the texture
        constexpr auto Upright = static_cast<Float>(0.999);

        // The plane over points that is 0 at the corner lowest along the direction and 1 at the highest
        Float4 spanPlane(const std::span<const Float4> corners, const Float4& direction) noexcept
        {
            auto first = Infinity<Float>();
            auto last = NegativeInfinity<Float>();
            for (const auto& corner : corners)
            {
                const auto place = dot3(corner, direction);
                first = min(first, place);
                last = max(last, place);
            }
            return blend<false, false, false, true>(zeroW(direction), Float4(-first)) / Float4(last - first);
        }

        [[nodiscard]] SlabSolid::Face faceOf(const SlabSolidGeometry::Face& geometryFace) noexcept
        {
            SlabSolid::Face face{};
            if (geometryFace.cornerCount == 0)
            {
                return face;
            }
            const std::span corners(geometryFace.corners, geometryFace.cornerCount);
            const auto& normal = geometryFace.normal;
            const auto leaning = y(normal);
            const auto flat = vectorization::abs(leaning) > Upright;
            const auto up = flat ? (leaning > Zero<Float>() ? -OneZ<Float4>() : OneZ<Float4>())
                                 : normalize3(zeroW(OneY<Float4>() - normal * Float4(leaning)));
            face.uPlane = spanPlane(corners, cross3(up, normal));
            face.vPlane = spanPlane(corners, up);
            return face;
        }
    }

    SlabSolid::SlabSolid(const std::initializer_list<std::initializer_list<Corner>> faceCorners)
        : geometry(faceCorners)
    {
        for (auto face = Zero<ASizeT>(); face < SlabSolidGeometry::FaceCount; ++face)
        {
            faces[face] = faceOf(geometry.faces[face]);
        }
    }

    SlabSolid::~SlabSolid() = default;

    AxisAlignedBoundingBox SlabSolid::getBounding() const noexcept
    {
        return bounding(geometry);
    }

    ASizeT SlabSolid::getFaceCount() const noexcept
    {
        auto count = Zero<ASizeT>();
        for (const auto& face : geometry.faces)
        {
            count += face.cornerCount == 0 ? Zero<ASizeT>() : One<ASizeT>();
        }
        return count;
    }

    namespace
    {
        void surfaceAt(
            const SlabSolid::Hit& hit, const RayCast& rayCast, const SlabSolid& solid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, hit.distance);
            const auto& face = solid.faces[hit.face];
            const auto normal = normalAt(solid.geometry, hit.face);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;
            intersectionOut.texCoords = mapOrthogonal(oneW(msVertex), face.uPlane, face.vPlane);
            intersectionOut.node = &solid;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const SlabSolid::Hit& hit, const RayCast& rayCast, const SlabSolid& solid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, hit.distance))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(hit, rayCast, solid, intersectionOut);
            return hit.distance;
        }
    }

    Float SlabSolid::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            nearestIntersection(rayCast, geometry, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
        );
    }

    Float SlabSolid::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool SlabSolid::isSolid() const noexcept
    {
        return true;
    }

    void SlabSolid::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        const auto [span, entryFace, exitFace] = crossings(rayCast.ray, geometry);
        addConvexSpan(
            rayCast, span, reinterpret_cast<ASizeT>(this), static_cast<UInt_32>(entryFace),
            static_cast<UInt_32>(exitFace), spansOut
        );
    }

    void SlabSolid::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(Hit{bound.distance, bound.surface}, rayCast, *this, intersectionOut);
    }

    SurfaceDifferentials SlabSolid::differentialsAt(const RayCast&, const FacetIntersection& hit) const noexcept
    {
        // the face whose normal is the hit's: of the slab whose normal lies closest along it, on the side it points to
        const auto cosines = zeroW(hit.msSurfaceNormal) * geometry.laneNormals;
        const auto slab = argmax(abs(cosines));
        const auto side = cosines[slab] < Zero<Float>() ? One<ASizeT>() : Zero<ASizeT>();
        const auto& face = faces[Two<ASizeT>() * slab + side];
        return {zeroW(face.uPlane), zeroW(face.vPlane)};
    }
}
