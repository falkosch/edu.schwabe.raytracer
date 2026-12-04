#pragma once

#include "../PlaneKDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class SamplingKDTreeBalancer : public PlaneKDTreeBalancer
    {
    public:
        ~SamplingKDTreeBalancer() override;

    protected:
        static const AxisAlignedBoundingBox geometryNodeBox(const GeometryNode& node) noexcept;

        [[nodiscard]] static const KDTreePlane
        sampleSplittingPlane(ASizeT axis, const AxisAlignedBoundingBox& bounding, const Float4& sample) noexcept;

        [[nodiscard]] static const KDTreePlane sampleSplittingPlane(
            ASizeT axis, const Float4& offset, const Float4& normalization, const Float4& sample
        ) noexcept;

        [[nodiscard]] static const KDTreePlane
        sampleSplittingPlane(ASizeT axis, Float offset, Float normalization, Float sample) noexcept;

        static const Float4 geometryNodeMinimumPredicate(const GeometryNode& node) noexcept;

        static const Float4 geometryNodeMaximumPredicate(const GeometryNode& node) noexcept;

        // the geometry by ascending minimum on the axis; equal ones stay in order
        [[nodiscard]] static const PGeometryNodeList
        geometrySortByMinimum(ASizeT axis, const PGeometryNodeList& geometry);
    };
}
