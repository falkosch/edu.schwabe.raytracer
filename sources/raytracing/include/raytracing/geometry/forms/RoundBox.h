#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A box around the origin with rounded edges and corners: the half extents include the rounding, primitives'
    // RoundBoxGeometry as a form. Its texture coordinates are the box's, per face (BoxTextureMapping::PerFace), an
    // edge's and a corner's those of the face whose axis is nearest to the normal.
    struct RoundBox : Form
    {
        // Its extents, its rounding and its test (primitives)
        RoundBoxGeometry geometry;
        // A cube from -1 to 1 with a rounding of 0.2
        RoundBox() noexcept;

        RoundBox(const Float3& halfExtents, Float radius) noexcept;

        ~RoundBox() override;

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
            return static_cast<Float>(83);
        }
    };
}
