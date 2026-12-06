#include "raytracing/geometry/forms/TruncatedPyramid.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/forms/ConvexCrossing.h"
#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "raytracing/geometry/forms/convex_span.h"

#include <cassert>

namespace raytracer
{
    TruncatedPyramid::TruncatedPyramid() noexcept : TruncatedPyramid(One<Float2>(), One<Float2>())
    {
    }

    TruncatedPyramid::TruncatedPyramid(const Float2& bottomHalfSizeIn, const Float2& topHalfSizeIn) noexcept
        : bottomHalfSize(bottomHalfSizeIn), topHalfSize(topHalfSizeIn), planes()
    {
        assert(x(bottomHalfSize) >= Zero<Float>() && y(bottomHalfSize) >= Zero<Float>());
        assert(x(topHalfSize) >= Zero<Float>() && y(topHalfSize) >= Zero<Float>());
        assert(x(bottomHalfSize) + x(topHalfSize) > Zero<Float>() && y(bottomHalfSize) + y(topHalfSize) > Zero<Float>());
        // The sides of the half sizes h(y) = m + k y between the caps, along x (lane x) and z (lane y): the planes
        // x = m + k y, i.e. (1, -k, 0) . p = m, normalized: across 1 / l, up -k / l, at the distance m / l
        const auto bottom = convert<Float4>(bottomHalfSize);
        const auto top = convert<Float4>(topHalfSize);
        const auto m = Half<Float4>() * (bottom + top);
        const auto k = Half<Float4>() * (top - bottom);
        const auto perLength = One<Float4>() / sqrt(multiplyAdd(k, k, One<Float4>()));
        // the columns of the transposed rows (across, up, 0, distance): the +x side's plane, the +z side's with its x
        // and z swapped
        const auto sides = transpose(MFloat4x4(perLength, -k * perLength, Zero<Float4>(), m * perLength));
        const auto sideX = sides.row0;
        const auto sideZ = swizzle<2, 1, 0, 3>(sides.row1);
        const auto mirrorX = Float4(NegativeOne<Float>(), One<Float>(), One<Float>(), One<Float>());
        planes[0] = OneY<Float4>() + OneW<Float4>();
        planes[1] = OneW<Float4>() - OneY<Float4>();
        planes[2] = sideX;
        planes[3] = sideX * mirrorX;
        planes[4] = sideZ;
        planes[5] = sideZ * swizzle<2, 1, 0, 3>(mirrorX);

        // the planes one per lane: the normals of 8 planes (two of none), their distances transposed in two blocks
        const Float3 normals[Float8::SIZE] = {
            convert<Float3>(planes[0]), convert<Float3>(planes[1]), convert<Float3>(planes[2]),
            convert<Float3>(planes[3]), convert<Float3>(planes[4]), convert<Float3>(planes[5]), Zero<Float3>(),
            Zero<Float3>()
        };
        laneNormals = Float3x8(normals);
        const auto first = transpose(MFloat4x4(planes[0], planes[1], planes[2], planes[3]));
        const auto second = transpose(MFloat4x4(planes[4], planes[5], OneW<Float4>(), OneW<Float4>()));
        alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
        store(first.row3, distances);
        store(second.row3, distances + Float4::SIZE);
        laneDistances = Float8(distances);
    }

    TruncatedPyramid::~TruncatedPyramid() = default;

    AxisAlignedBoundingBox TruncatedPyramid::getBounding() const noexcept
    {
        const auto halfX = max(x(bottomHalfSize), x(topHalfSize));
        const auto halfZ = max(y(bottomHalfSize), y(topHalfSize));
        return AxisAlignedBoundingBox(
            Float4(-halfX, NegativeOne<Float>(), -halfZ, One<Float>()), Float4(halfX, One<Float>(), halfZ, One<Float>())
        );
    }

    ASizeT TruncatedPyramid::getFaceCount() const noexcept
    {
        return PlaneCount;
    }

    namespace
    {
        // The span of the ray's line in the polyhedron, and per plane where the ray enters its half-space and where it
        // leaves it (infinite where it doesn't): onSpan(span, entries, exits), onMiss() where it misses. It enters the
        // polyhedron through the plane of the largest entry, leaves it through that of the smallest exit
        template <typename OnMiss, typename OnSpan>
        auto polyhedronSpan(
            const RayCast& rayCast, const Float3x8& normals, const Float8& distances, const OnMiss& onMiss,
            const OnSpan& onSpan
        ) noexcept
        {
            // per plane: how the ray runs against its normal, how far inside its half-space it starts, where it crosses
            // it
            const auto facings = dot(normals, convert<Float3>(rayCast.ray.direction));
            const auto insides = distances - dot(normals, convert<Float3>(rayCast.ray.origin));
            // running along a plane outside it, the ray misses
            if (anyTrue((facings == Zero<Float8>()) & (insides < Zero<Float8>())))
            {
                return onMiss();
            }
            const auto crossings = insides / facings;
            // the entry is the last plane the ray enters, the exit the first it leaves (the planes it runs along, a NaN
            // or an infinity, take part in neither)
            const auto entries = select(facings < Zero<Float8>(), crossings, NegativeInfinity<Float8>());
            const auto exits = select(facings > Zero<Float8>(), crossings, Infinity<Float8>());
            const auto entry = max(entries);
            const auto exit = min(exits);
            if (entry > exit || exit < Zero<Float>())
            {
                return onMiss();
            }
            return onSpan(Float4(entry, exit), entries, exits);
        }
    }

    TruncatedPyramid::Hit convexPolyhedronIntersection(
        const RayCast& rayCast, const Float3x8& normals, const Float8& distances, const Size2::ValueType originId
    ) noexcept
    {
        return polyhedronSpan(
            rayCast, normals, distances,
            [&] { return TruncatedPyramid::Hit{rayCast.maxDistance, Zero<ASizeT>()}; },
            [&](const Float4& span, const Float8& entries, const Float8& exits)
            {
                const auto [distance, side] = seenCrossing(rayCast, span, originId);
                return TruncatedPyramid::Hit{
                    distance, side == ConvexCrossing::Entry ? argmax(entries) : argmin(exits)
                };
            }
        );
    }

    namespace
    {
        void surfaceAt(
            const TruncatedPyramid::Hit& hit, const RayCast& rayCast, const TruncatedPyramid& pyramid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            const auto msVertex = point(rayCast.ray, hit.distance);
            const auto normal = zeroW(pyramid.planes[hit.plane]);
            intersectionOut.msVertex = msVertex;
            intersectionOut.msSurfaceNormal = normal;
            intersectionOut.vertex = msVertex;
            intersectionOut.surfaceNormal = normal;
            intersectionOut.smoothedNormal = normal;

            // the planes in the order of the box's faces, their face's axis that of its plane
            intersectionOut.texCoords = boxFaceCoordinates(msVertex, pyramid.getBounding(), hit.plane);
            intersectionOut.node = &pyramid;
        }

        [[nodiscard]] Float computeFacetIntersection(
            const TruncatedPyramid::Hit& hit, const RayCast& rayCast, const TruncatedPyramid& pyramid,
            FacetIntersection& intersectionOut
        ) noexcept
        {
            if (outOfReach(rayCast, hit.distance))
            {
                return rayCast.maxDistance;
            }
            surfaceAt(hit, rayCast, pyramid, intersectionOut);
            return hit.distance;
        }
    }

    Float TruncatedPyramid::findNearestIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return computeFacetIntersection(
            convexPolyhedronIntersection(rayCast, laneNormals, laneDistances, reinterpret_cast<ASizeT>(this)), rayCast,
            *this, intersectionOut
        );
    }

    Float TruncatedPyramid::findAnyIntersection(
        const RayCast& rayCast, const FacetIntersection* const, FacetIntersection& intersectionOut
    ) const noexcept
    {
        return findNearestIntersection(rayCast, nullptr, intersectionOut);
    }

    bool TruncatedPyramid::isSolid() const noexcept
    {
        return true;
    }

    void TruncatedPyramid::findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept
    {
        polyhedronSpan(
            rayCast, laneNormals, laneDistances, [] {},
            [&](const Float4& span, const Float8& entries, const Float8& exits)
            {
                addConvexSpan(
                    rayCast, span, reinterpret_cast<ASizeT>(this), static_cast<UInt_32>(argmax(entries)),
                    static_cast<UInt_32>(argmin(exits)), spansOut
                );
            }
        );
    }

    void TruncatedPyramid::spanIntersection(
        const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
    ) const noexcept
    {
        surfaceAt(Hit{bound.distance, bound.surface}, rayCast, *this, intersectionOut);
    }
}
