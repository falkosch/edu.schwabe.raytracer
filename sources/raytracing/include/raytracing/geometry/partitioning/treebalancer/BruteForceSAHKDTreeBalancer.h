#pragma once

#include "SAHKDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class BruteForceSAHKDTreeBalancer : public SAHKDTreeBalancer
    {
    public:
        ~BruteForceSAHKDTreeBalancer() override;

    private:
        [[nodiscard]] KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const override;
    };
}
