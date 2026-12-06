#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The quartic sphere x^4 + y^4 + z^4 = 1: a sphere on the way to the box from -1 to 1 that it touches in the middle
    // of each face, without flat parts or edges. A closed convex solid: rays enter it through front faces and leave
    // through back faces, as a sphere's. Its texture coordinates are the box's, per face (BoxTextureMapping::PerFace),
    // of the face whose axis is nearest to the normal.
    struct QuarticSphere : Form
    {
        QuarticSphere() noexcept;

        ~QuarticSphere() override;

        // The outward unit normal at a point of the surface
        static Float4 normalAt(const Float4& point) noexcept;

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
            return static_cast<Float>(185);
        }
    };

    // The distance along the ray (its direction of any length) to the quartic sphere, as a sphere's test: the entry (a
    // front face) unless front faces are culled, else the exit (a back face) unless those are, and not the one where a
    // ray starts on it itself (originId); the ray's maxDistance where it misses. The quartic is convex along the ray:
    // its lowest point tells whether the ray hits, and a few steps from there to either side where.
    [[nodiscard]] Float quarticSphereIntersection(const RayCast& rayCast, Size2::ValueType originId) noexcept;
}
