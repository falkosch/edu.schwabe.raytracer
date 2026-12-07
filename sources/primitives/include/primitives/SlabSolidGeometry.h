#pragma once

#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // A closed convex solid between up to four pairs of parallel planes, some of which may have one plane only (a
    // prism, a wedge, an octahedron): its slabs. Rays enter it through front faces and leave through back faces, as a
    // box's. Its faces count two per slab: the one the slab's normal points out of, then the opposite one.
    struct [[nodiscard]] SlabSolidGeometry
    {
        static constexpr ASizeT SlabCount = 4;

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

        // The slabs one per SIMD lane: their unit normals, component-wise (w 0), and the heights along them between
        // which the solid lies
        MFloat4x4 laneNormals;
        Float4 lowest;
        Float4 highest;

        // No slabs: all space
        SlabSolidGeometry() noexcept;

        // The slabs' unit normals (a row each, w 0) and the heights along them between which the solid lies, a slab
        // per lane
        SlabSolidGeometry(const MFloat4x4& normals, const Float4& lowest, const Float4& highest) noexcept;
    };

    // The span of the ray's line (its direction of any length) in the solid, whether behind its start or ahead (none
    // where it ends behind it), without culling or reach: the span a CSG operand has
    SlabSolidGeometry::Span crossings(const Ray& ray, const SlabSolidGeometry& solid) noexcept;

    // The hit of the ray (its direction of any length) on the solid, as a box's test: where it enters the last slab (a
    // front face) unless front faces are culled or the ray starts on the solid itself (originId), else where it leaves
    // the first one (a back face) unless back faces are culled
    [[nodiscard]] SlabSolidGeometry::Hit
    nearestIntersection(const RayCast& rayCast, const SlabSolidGeometry& solid, Size2::ValueType originId) noexcept;
}
