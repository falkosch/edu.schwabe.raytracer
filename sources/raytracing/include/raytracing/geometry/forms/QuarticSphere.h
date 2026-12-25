#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The quartic sphere x^4 + y^4 + z^4 = 1: a sphere on the way to the box from -1 to 1 that it touches in the middle
    // of each face, without flat parts or edges, primitives' QuarticSphereGeometry as a form. Its texture coordinates
    // are the box's, per face (BoxTextureMapping::PerFace), of the face whose axis is nearest to the normal.
    struct QuarticSphere : Form
    {
        // Its test (primitives)
        QuarticSphereGeometry geometry;

        QuarticSphere() noexcept;

        ~QuarticSphere() override;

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

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(185);
        }
    };
}
