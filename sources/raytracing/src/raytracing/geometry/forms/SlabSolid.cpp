#include "raytracing/geometry/forms/SlabSolid.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/convex_span.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // A face whose normal is nearer to the y axis is a top or bottom face to the texture
        constexpr auto Upright = static_cast<Float>(0.999);

        // The plane over points that is 0 at the corner lowest along the direction and 1 at the highest
        Float4 spanPlane(const std::vector<Float4>& corners, const Float4& direction) noexcept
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

        [[nodiscard]] SlabSolid::Face faceOf(const std::initializer_list<SlabSolid::Corner> corners)
        {
            SlabSolid::Face face{};
            for (const auto& [x, y, z] : corners)
            {
                face.corners.emplace_back(x, y, z, One<Float>());
            }
            if (face.corners.empty())
            {
                return face;
            }
            face.normal = normalize3(
                zeroW(cross3(face.corners[1] - face.corners[0], face.corners[2] - face.corners[0]))
            );
            const auto leaning = y(face.normal);
            const auto flat = vectorization::abs(leaning) > Upright;
            const auto up = flat ? (leaning > Zero<Float>() ? -OneZ<Float4>() : OneZ<Float4>())
                                 : normalize3(zeroW(OneY<Float4>() - face.normal * Float4(leaning)));
            face.uPlane = spanPlane(face.corners, cross3(up, face.normal));
            face.vPlane = spanPlane(face.corners, up);
            return face;
        }
    }

    SlabSolid::SlabSolid(const std::initializer_list<std::initializer_list<Corner>> faceCorners)
    {
        assert(faceCorners.size() == 2 * SlabCount);
        auto minimum = Infinity<Float4>();
        auto maximum = NegativeInfinity<Float4>();
        auto* face = faces;
        for (const auto& corners : faceCorners)
        {
            *face = faceOf(corners);
            for (const auto& corner : face->corners)
            {
                minimum = min(minimum, corner);
                maximum = max(maximum, corner);
            }
            ++face;
        }
        bounding = AxisAlignedBoundingBox(oneW(minimum), oneW(maximum));

        alignas(XMM_ALIGNMENT) Float lowestHeights[SlabCount];
        alignas(XMM_ALIGNMENT) Float highestHeights[SlabCount];
        for (auto slab = Zero<ASizeT>(); slab < SlabCount; ++slab)
        {
            const auto& front = faces[2 * slab];
            const auto& back = faces[2 * slab + 1];
            assert(!front.corners.empty());
            assert(back.corners.empty() || dot3(front.normal, back.normal) < static_cast<Float>(-0.9999));
            highestHeights[slab] = dot3(front.corners.front(), front.normal);
            lowestHeights[slab] =
                back.corners.empty() ? -SlabSolidGeometry::FarAway : dot3(back.corners.front(), front.normal);
        }
        geometry = SlabSolidGeometry(
            MFloat4x4(faces[0].normal, faces[2].normal, faces[4].normal, faces[6].normal), Float4(lowestHeights),
            Float4(highestHeights)
        );
    }

    SlabSolid::~SlabSolid() = default;

    AxisAlignedBoundingBox SlabSolid::getBounding() const noexcept
    {
        return bounding;
    }

    ASizeT SlabSolid::getFaceCount() const noexcept
    {
        auto count = Zero<ASizeT>();
        for (const auto& face : faces)
        {
            count += face.corners.empty() ? Zero<ASizeT>() : One<ASizeT>();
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
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = face.normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = face.normal;
            intersectionOut.smoothedNormal = face.normal;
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
}
