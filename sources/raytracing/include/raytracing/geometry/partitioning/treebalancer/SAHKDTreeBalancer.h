#pragma once

#include "SamplingKDTreeBalancer.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class SAHKDTreeBalancer : public SamplingKDTreeBalancer
    {
    public:
        ~SAHKDTreeBalancer() override;

    protected:
        static void testSplit(
            const KDTreeBuildParameters& parameters, const Float4& position, ASizeT axis,
            const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& parentBounding, Float& bestCost,
            KDTreePlane& bestPlane
        );

        // Evaluates the splits at the candidates' coordinates on the axis, boxes being the geometry's bounding boxes
        // (geometryNodeBoxes). Of equally cheap splits, the first candidate's wins.
        static void sweepFindBestSplit(
            const KDTreeBuildParameters& parameters, ASizeT axis, const PGeometryNodeList& geometry,
            const std::vector<AxisAlignedBoundingBox>& boxes, const AxisAlignedBoundingBox& parentBounding,
            const std::vector<Float>& candidates, Float& bestCost, KDTreePlane& bestPlane
        );

        static AxisAlignedBoundingBox geometryNodeBounding(const GeometryNode& node) noexcept;
    };
}
