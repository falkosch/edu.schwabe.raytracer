#pragma once

#include "SAHKDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class FixedIterationsSAHKDTreeBalancer : public SAHKDTreeBalancer
    {
    public:
        static constexpr ASizeT GeometryNodesSizeThreshold = 25;

        FixedIterationsSAHKDTreeBalancer() noexcept;

        FixedIterationsSAHKDTreeBalancer(ASizeT geometryNodesSizeThreshold) noexcept;

        ~FixedIterationsSAHKDTreeBalancer() override;

        [[nodiscard]] const KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const override;

    protected:
        ASizeT geometryNodesSizeThreshold;
    };
}
