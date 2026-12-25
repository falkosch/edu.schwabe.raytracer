#pragma once

#include "Form.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A truncated pyramid around the y axis from y = -1 to y = 1: a rectangle at each end, centered on the axis with
    // its sides along x and z (a box for equal sizes, a pyramid or a wedge for sizes 0 at an end), primitives'
    // TruncatedPyramidGeometry as a form. Its texture coordinates are a box's per face, from its corners projected
    // along the face's axis.
    struct TruncatedPyramid : Form
    {
        using Hit = TruncatedPyramidGeometry::Hit;

        static constexpr ASizeT PlaneCount = TruncatedPyramidGeometry::PlaneCount;

        // Its sizes, its planes and its test (primitives)
        TruncatedPyramidGeometry geometry;
        // A box from -1 to 1
        TruncatedPyramid() noexcept;

        TruncatedPyramid(const Float2& bottomHalfSize, const Float2& topHalfSize) noexcept;

        ~TruncatedPyramid() override;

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

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override
        {
            return static_cast<Float>(27);
        }
    };
}
