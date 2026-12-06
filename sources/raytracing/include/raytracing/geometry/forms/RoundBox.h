#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A box around the origin with rounded edges and corners: the half extents include the rounding, whose radius is at
    // most the smallest of them (a sphere where it is all three) and at least 0.001 (a sharp box in effect). What a
    // ball of the radius covers whose center moves in the core, the smaller box. A closed convex solid: rays enter it
    // through front faces and leave through back faces, as a box's. Its texture coordinates are the box's, per face
    // (BoxTextureMapping::PerFace), an edge's and a corner's those of the face whose axis is nearest to the normal.
    struct RoundBox : Form
    {
        Float4 halfExtents;
        Float radius;

        // The half extents of the core, also one axis per SoA vector for the test
        Float4 core;
        Float3x8 coreLanes;

        // A cube from -1 to 1 with a rounding of 0.2
        RoundBox() noexcept;

        RoundBox(const Float3& halfExtents, Float radius) noexcept;

        ~RoundBox() override;

        // The outward unit normal at a point of the surface
        [[nodiscard]] Float4 normalAt(const Float4& point) const noexcept;

        AxisAlignedBoundingBox getBounding() const noexcept override;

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
            return static_cast<Float>(83);
        }
    };

    // The distance along the ray (its direction of any length) to the round box, as a box's test: the entry (a front
    // face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a ray
    // starts on it itself (originId); the ray's maxDistance where it misses. The squared distance from the core is
    // convex along the ray and a quadratic between the planes of the core's faces: the test finds the pieces in which
    // it falls below the squared radius and rises above it again, and solves those two.
    [[nodiscard]] Float
    roundBoxIntersection(const RayCast& rayCast, const RoundBox& box, Size2::ValueType originId) noexcept;
}
