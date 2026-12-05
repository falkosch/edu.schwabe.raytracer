#pragma once

#include "../PlaneKDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class MaxAxisKDTreeBalancer : public PlaneKDTreeBalancer
    {
    public:
        MaxAxisKDTreeBalancer() noexcept;

        ~MaxAxisKDTreeBalancer() override;

    private:
        [[nodiscard]] KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const override;
    };
}
