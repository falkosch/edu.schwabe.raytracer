#pragma once

#include "KDTreeBalancer.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Splits space by the planes that the subclasses find: geometry that straddles one goes into the leaves on both
    // sides, whose boxes end at the plane.
    class PlaneKDTreeBalancer : public KDTreeBalancer
    {
        [[nodiscard]] bool split(
            const KDTreeBuildParameters& parameters, Subtree subtree, Subtree& childA, Subtree& childB
        ) const override;

        // the geometry that overlaps the left and the right bounding, in its order
        static void sort(
            const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
            const AxisAlignedBoundingBox& rightBounding, std::unique_ptr<PGeometryNodeList>& leftGeometry,
            std::unique_ptr<PGeometryNodeList>& rightGeometry
        );

        [[nodiscard]] virtual const KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const = 0;

    public:
        ~PlaneKDTreeBalancer() override;
    };
}
