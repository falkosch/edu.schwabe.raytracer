#include "raytracing/geometry/forms/SlabSolid.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/convex_span.h"

#include <cassert>

namespace raytracer
{
    namespace
    {
        // The height of a plane that isn't there, and how far away a ray along a slab's planes crosses them per unit
        // between them
        constexpr auto FarAway = static_cast<Float>(1e12);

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
        : lowest(-FarAway), highest(FarAway)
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
            lowestHeights[slab] = back.corners.empty() ? -FarAway : dot3(back.corners.front(), front.normal);
        }
        lowest = Float4(lowestHeights);
        highest = Float4(highestHeights);
        laneNormals = transpose(MFloat4x4(faces[0].normal, faces[2].normal, faces[4].normal, faces[6].normal));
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
        // The span of the ray's line in the solid, and per slab where the ray enters and leaves it and how it runs
        // along the slab's normal, which tell the faces (slabFace): onSpan(span, entries, exits, facings), onMiss()
        // where it misses
        template <typename OnMiss, typename OnSpan>
        auto slabSpan(
            const RayCast& rayCast, const SlabSolid& solid, const OnMiss& onMiss, const OnSpan& onSpan
        ) noexcept
        {
            // along each slab's normal: how the ray runs, where it starts, where it meets the slab's two planes
            const auto& direction = rayCast.ray.direction;
            const auto& origin = rayCast.ray.origin;
            const auto& normals = solid.laneNormals;
            const auto facings = multiplyAdd(
                normals.row0, xxxx(direction),
                multiplyAdd(normals.row1, yyyy(direction), normals.row2 * zzzz(direction))
            );
            const auto heights = multiplyAdd(
                normals.row0, xxxx(origin), multiplyAdd(normals.row1, yyyy(origin), normals.row2 * zzzz(origin))
            );
            const auto perFacing = clamp(One<Float4>() / facings, Float4(-FarAway), Float4(FarAway));
            const auto toLowest = (solid.lowest - heights) * perFacing;
            const auto toHighest = (solid.highest - heights) * perFacing;
            const auto entries = min(toLowest, toHighest);
            const auto exits = max(toLowest, toHighest);
            const auto entry = max(entries);
            const auto exit = min(exits);
            if (entry > exit || exit < Zero<Float>())
            {
                return onMiss();
            }
            return onSpan(Float4(entry, exit), entries, exits, facings);
        }

        // The face where the ray enters (or leaves) the solid: it enters through the face that the slab's normal points
        // out of where it runs against the normal
        [[nodiscard]] ASizeT slabFace(
            const Float4& entries, const Float4& exits, const Float4& facings, const bool enters
        ) noexcept
        {
            const auto slab = enters ? argmax(entries) : argmin(exits);
            const auto against = static_cast<ASizeT>(isNegative(facings) >> slab & 1);
            return 2 * slab + (enters ? One<ASizeT>() - against : against);
        }
    }

    SlabSolid::Hit
    slabSolidIntersection(const RayCast& rayCast, const SlabSolid& solid, const Size2::ValueType originId) noexcept
    {
        return slabSpan(
            rayCast, solid, [&] { return SlabSolid::Hit{rayCast.maxDistance, Zero<ASizeT>()}; },
            [&](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                const auto [distance, side] = seenCrossing(rayCast, span, originId);
                return SlabSolid::Hit{distance, slabFace(entries, exits, facings, side == ConvexCrossing::Entry)};
            }
        );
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
            slabSolidIntersection(rayCast, *this, reinterpret_cast<ASizeT>(this)), rayCast, *this, intersectionOut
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
        slabSpan(
            rayCast, *this, [] {},
            [&](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                addConvexSpan(
                    rayCast, span, reinterpret_cast<ASizeT>(this),
                    static_cast<UInt_32>(slabFace(entries, exits, facings, true)),
                    static_cast<UInt_32>(slabFace(entries, exits, facings, false)), spansOut
                );
            }
        );
    }

    void SlabSolid::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(Hit{bound.distance, bound.surface}, rayCast, *this, intersectionOut);
    }
}
