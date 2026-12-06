#pragma once

#include "Form.h"

#include <initializer_list>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A closed convex solid between up to four pairs of parallel planes, some of which may have one plane only (a
    // prism, a wedge, an octahedron). Rays enter it through front faces and leave through back faces, as a box's. Its
    // texture coordinates are per face, as the box's: each face has the whole texture, from edge to edge, upright as
    // seen from outside, the top face with -z up and the bottom face with +z up.
    struct SlabSolid : Form
    {
        static constexpr ASizeT SlabCount = 4;

        struct Corner
        {
            Float x;
            Float y;
            Float z;
        };

        struct Face
        {
            // counterclockwise as seen from outside
            std::vector<Float4> corners;

            // outwards
            Float4 normal;

            // the texture coordinates as planes over the point (w 1)
            Float4 uPlane;
            Float4 vPlane;
        };

        // Where a ray meets it: the distance and the face there (an index into the faces). The distance is the ray's
        // maxDistance where it misses, as the forms' tests have it.
        struct Hit
        {
            Float distance;
            ASizeT face;
        };

        // Two per slab: the one its normal points out of, then the opposite one (without corners where there is none)
        Face faces[2 * SlabCount];

        // The slabs one per SIMD lane: their unit normals, component-wise (w 0), and the heights along them between
        // which the solid lies
        MFloat4x4 laneNormals;
        Float4 lowest;
        Float4 highest;

        ~SlabSolid() override;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        void spanIntersection(
            const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(25);
        }

    protected:
        // The faces by their corners in the order of the member faces, an empty one for a slab's missing second plane
        explicit SlabSolid(std::initializer_list<std::initializer_list<Corner>> faceCorners);

    private:
        AxisAlignedBoundingBox bounding;
    };

    // The hit of the ray (its direction of any length) on the solid, as a box's test: where it enters the last slab (a
    // front face) unless front faces are culled or the ray starts on the solid itself (originId), else where it leaves
    // the first one (a back face) unless back faces are culled
    [[nodiscard]] SlabSolid::Hit
    slabSolidIntersection(const RayCast& rayCast, const SlabSolid& solid, Size2::ValueType originId) noexcept;
}
