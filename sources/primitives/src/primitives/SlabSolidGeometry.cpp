#include "primitives/SlabSolidGeometry.h"
#include "../stdafx.h"

#include "primitives/ConvexCrossing.h"

#include <cassert>

namespace primitives
{
    namespace
    {
        using Face = SlabSolidGeometry::Face;

        [[nodiscard]] Face faceOf(const std::initializer_list<SlabSolidGeometry::Corner> corners) noexcept
        {
            assert(corners.size() <= SlabSolidGeometry::MaxCorners);
            Face face{};
            for (const auto& [x, y, z] : corners)
            {
                face.corners[face.cornerCount++] = Float4(x, y, z, One<Float>());
            }
            const auto count = face.cornerCount;
            if (count == 0)
            {
                return face;
            }
            face.normal = normalize3(
                zeroW(cross3(face.corners[1] - face.corners[0], face.corners[2] - face.corners[0]))
            );

            // the lanes beyond the corners: the last corner without an edge, which is no nearer than its edges' ends
            // and has nothing beyond it
            Float3 laneCorners[Float3x8::SIZE_SOA];
            Float3 laneEdges[Float3x8::SIZE_SOA];
            for (auto lane = Zero<ASizeT>(); lane < Float3x8::SIZE_SOA; ++lane)
            {
                const auto& corner = face.corners[min(lane, count - 1)];
                const auto& next = face.corners[lane < count ? (lane + 1) % count : count - 1];
                laneCorners[lane] = convert<Float3>(corner);
                laneEdges[lane] = convert<Float3>(next - corner);
            }
            face.laneCorners = Float3x8(laneCorners);
            face.laneEdges = Float3x8(laneEdges);
            face.laneOutwards = cross(face.laneEdges, Float3x8(convert<Float3>(face.normal)));
            const auto squaredEdges = dot(face.laneEdges, face.laneEdges);
            face.perSquaredEdges =
                select(squaredEdges > Zero<Float8>(), One<Float8>() / squaredEdges, Zero<Float8>());
            return face;
        }
    }

    SlabSolidGeometry::SlabSolidGeometry(
        const std::initializer_list<std::initializer_list<Corner>> faceCorners
    ) noexcept
    {
        assert(faceCorners.size() == FaceCount);
        auto minimum = Infinity<Float4>();
        auto maximum = NegativeInfinity<Float4>();
        auto* face = faces;
        for (const auto& corners : faceCorners)
        {
            *face = faceOf(corners);
            for (auto corner = Zero<ASizeT>(); corner < face->cornerCount; ++corner)
            {
                minimum = min(minimum, face->corners[corner]);
                maximum = max(maximum, face->corners[corner]);
            }
            ++face;
        }
        bounds = AxisAlignedBoundingBox(oneW(minimum), oneW(maximum));

        for (auto slab = Zero<ASizeT>(); slab < SlabCount; ++slab)
        {
            const auto& front = faces[2 * slab];
            const auto& back = faces[2 * slab + 1];
            assert(front.cornerCount != 0);
            assert(back.cornerCount == 0 || dot3(front.normal, back.normal) < static_cast<Float>(-0.9999));
            highest[slab] = dot3(front.corners[0], front.normal);
            lowest[slab] = back.cornerCount == 0 ? -FarAway : dot3(back.corners[0], front.normal);
        }
        laneNormals = transpose(MFloat4x4(faces[0].normal, faces[2].normal, faces[4].normal, faces[6].normal));
    }

    namespace
    {
        // The span of the ray's line in the solid, and per slab where the ray enters and leaves it and how it runs
        // along the slab's normal, which tell the faces (slabFace): onSpan(span, entries, exits, facings), onMiss()
        // where it misses
        template <typename OnMiss, typename OnSpan>
        auto slabSpan(
            const Ray& ray, const SlabSolidGeometry& solid, const OnMiss& onMiss, const OnSpan& onSpan
        ) noexcept
        {
            // along each slab's normal: how the ray runs, where it starts, where it meets the slab's two planes
            const auto& direction = ray.direction;
            const auto& origin = ray.origin;
            const auto& normals = solid.laneNormals;
            const auto facings = multiplyAdd(
                normals.row0, xxxx(direction),
                multiplyAdd(normals.row1, yyyy(direction), normals.row2 * zzzz(direction))
            );
            const auto heights = multiplyAdd(
                normals.row0, xxxx(origin), multiplyAdd(normals.row1, yyyy(origin), normals.row2 * zzzz(origin))
            );
            const auto perFacing = clamp(
                One<Float4>() / facings, Float4(-SlabSolidGeometry::FarAway), Float4(SlabSolidGeometry::FarAway)
            );
            const auto toLowest = (solid.lowest - heights) * perFacing;
            const auto toHighest = (solid.highest - heights) * perFacing;
            auto entries = min(toLowest, toHighest);
            auto exits = max(toLowest, toHighest);

            // A ray along a slab is between its planes all the way or nowhere, one in a face's plane too: by the clamped
            // reciprocal it entered or left there at its origin, and its reverse had the other half
            const auto along = abs(perFacing) >= Float4(SlabSolidGeometry::FarAway);
            if (isNegative(along) != 0)
            {
                const auto between = (heights >= solid.lowest) & (heights <= solid.highest);
                entries = blendMasked(entries, blendMasked(Infinity<Float4>(), NegativeInfinity<Float4>(), between), along);
                exits = blendMasked(exits, blendMasked(NegativeInfinity<Float4>(), Infinity<Float4>(), between), along);
            }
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

    SlabSolidGeometry::Hit nearestIntersection(
        const RayCast& rayCast, const SlabSolidGeometry& solid, const Size2::ValueType originId
    ) noexcept
    {
        return slabSpan(
            rayCast.ray, solid, [&] { return SlabSolidGeometry::Hit{rayCast.maxDistance, Zero<ASizeT>()}; },
            [&](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                const auto [distance, side] = seenCrossing(rayCast, span, originId);
                return SlabSolidGeometry::Hit{
                    distance, slabFace(entries, exits, facings, side == ConvexCrossing::Entry)
                };
            }
        );
    }

    SlabSolidGeometry::Span crossings(const Ray& ray, const SlabSolidGeometry& solid) noexcept
    {
        return slabSpan(
            ray, solid,
            []
            {
                return SlabSolidGeometry::Span{
                    OneX<Float4>(), Zero<ASizeT>(), Zero<ASizeT>()
                };
            },
            [](const Float4& span, const Float4& entries, const Float4& exits, const Float4& facings)
            {
                return SlabSolidGeometry::Span{
                    span, slabFace(entries, exits, facings, true), slabFace(entries, exits, facings, false)
                };
            }
        );
    }

    Float signedDistance(const SlabSolidGeometry& solid, const Float4& point) noexcept
    {
        // along each slab's normal: beyond its higher plane or its lower one (a plane that isn't there is far away)
        const auto& normals = solid.laneNormals;
        const auto heights = multiplyAdd(
            normals.row0, xxxx(point), multiplyAdd(normals.row1, yyyy(point), normals.row2 * zzzz(point))
        );
        const auto deepest = max(max(heights - solid.highest, solid.lowest - heights));
        if (!(deepest > Zero<Float>()))
        {
            return deepest;
        }

        // outside: the nearest face's distance, each a polygon's (Inigo Quilez' udTriangle and udQuad,
        // https://iquilezles.org/articles/distfunctions/, for any convex polygon): its plane's where the point lies
        // beside the face, on the inner side of every edge, else the nearest edge's as a segment
        const Float3x8 lanePoint(convert<Float3>(point));
        auto nearest = Infinity<Float>();
        for (const auto& face : solid.faces)
        {
            if (face.cornerCount == 0)
            {
                continue;
            }
            const auto fromCorners = lanePoint - face.laneCorners;
            const auto along =
                clamp(dot(fromCorners, face.laneEdges) * face.perSquaredEdges, Zero<Float8>(), One<Float8>());
            const auto fromEdges = fromCorners - face.laneEdges * along;
            const auto beside = allTrue(dot(fromCorners, face.laneOutwards) <= Zero<Float8>());
            const auto height = dot3(point - face.corners[0], face.normal);
            nearest = min(nearest, select(beside, sqr(height), min(dot(fromEdges, fromEdges))));
        }
        return vectorization::sqrt(nearest);
    }

    Float4 normalAt(const SlabSolidGeometry& solid, const ASizeT face) noexcept
    {
        return solid.faces[face].normal;
    }

    AxisAlignedBoundingBox bounding(const SlabSolidGeometry& solid) noexcept
    {
        return solid.bounds;
    }
}
