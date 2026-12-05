#pragma once

#include "../PlaneKDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class RotatingAxisKDTreeBalancer : public PlaneKDTreeBalancer
    {
    public:
        static constexpr ASizeT D = 3;

        RotatingAxisKDTreeBalancer() noexcept;

        ~RotatingAxisKDTreeBalancer() override;

    private:
        [[nodiscard]] KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const override;
    };
}
