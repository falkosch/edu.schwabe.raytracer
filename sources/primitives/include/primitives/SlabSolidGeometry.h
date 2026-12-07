#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

#include <initializer_list>

namespace primitives
{
    using namespace vectorization;

    // A closed convex solid between up to four pairs of parallel planes, some of which may have one plane only (a
    // prism, a wedge, an octahedron): its slabs. Rays enter it through front faces and leave through back faces, as a
    // box's. Its faces count two per slab: the one the slab's normal points out of, then the opposite one.
    struct [[nodiscard]] SlabSolidGeometry
    {
        static constexpr ASizeT SlabCount = 4;
        static constexpr ASizeT FaceCount = 2 * SlabCount;

        // A face has at most this many corners: a hexagon
        static constexpr ASizeT MaxCorners = 6;

        // The height of a plane that isn't there (the lowest of a slab with one plane, negated), and how far away a ray
        // along a slab's planes crosses them per unit between them
        static constexpr auto FarAway = static_cast<Float>(1e12);

        // Where a ray meets it: the distance and the face there (an index into the faces). The distance is the ray's
        // maxDistance where it misses, as the shapes' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT face;
        };

        // The span of a ray's line in it (the distances where it enters, x, and leaves, y; x > y where it misses) and
        // the faces there
        struct Span
        {
            Float4 span;
            ASizeT entryFace;
            ASizeT exitFace;
        };

        struct Corner
        {
            Float x;
            Float y;
            Float z;
        };

        // A face: a convex polygon. A slab's missing second plane is a face without corners.
        struct Face
        {
            // Its corners one per lane, the lanes beyond them repeating the last one, and from each the edge to the
            // next corner (none in the lanes beyond), for the distance
            Float3x8 laneCorners;
            Float3x8 laneEdges;

            // Per edge the direction in the face's plane that points out of the face, of the edge's length
            Float3x8 laneOutwards;

            // 1 per the edges' squared lengths, 0 in the lanes without an edge
            Float8 perSquaredEdges;

            // counterclockwise as seen from outside (w 1), cornerCount of them
            Float4 corners[MaxCorners];

            // outwards, of length 1 (w 0)
            Float4 normal;

            ASizeT cornerCount;
        };

        // The slabs one per SIMD lane: their unit normals, component-wise (w 0), and the heights along them between
        // which the solid lies
        MFloat4x4 laneNormals;
        Float4 lowest;
        Float4 highest;

        // Two per slab: the one its normal points out of, then the opposite one (without corners where there is none)
        Face faces[FaceCount];

        // The box around the corners
        AxisAlignedBoundingBox bounds;

        // The faces by their corners in the order of the member faces, an empty one for a slab's missing second plane.
        // The slabs' normals and heights are the faces'.
        explicit SlabSolidGeometry(std::initializer_list<std::initializer_list<Corner>> faceCorners) noexcept;
    };

    // The span of the ray's line (its direction of any length) in the solid, whether behind its start or ahead (none
    // where it ends behind it), without culling or reach: the span a CSG operand has
    SlabSolidGeometry::Span crossings(const Ray& ray, const SlabSolidGeometry& solid) noexcept;

    // The hit of the ray (its direction of any length) on the solid, as a box's test: where it enters the last slab (a
    // front face) unless front faces are culled or the ray starts on the solid itself (originId), else where it leaves
    // the first one (a back face) unless back faces are culled
    [[nodiscard]] SlabSolidGeometry::Hit
    nearestIntersection(const RayCast& rayCast, const SlabSolidGeometry& solid, Size2::ValueType originId) noexcept;

    // The outward unit normal of a face (an index into the faces; w 0)
    Float4 normalAt(const SlabSolidGeometry& solid, ASizeT face) noexcept;

    // The box around its corners
    AxisAlignedBoundingBox bounding(const SlabSolidGeometry& solid) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside, exact everywhere. Inside it is
    // the largest of the distances from the slabs' planes; outside the least distance from a face: from its plane
    // beside the face, else from the nearest of its edges, a face's edges in lanes (Inigo Quilez' udTriangle and
    // udQuad for convex polygons, https://iquilezles.org/articles/distfunctions/).
    [[nodiscard]] Float signedDistance(const SlabSolidGeometry& solid, const Float4& point) noexcept;
}
