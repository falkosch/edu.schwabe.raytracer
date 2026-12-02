#pragma once

#include "../KDTreeBalancer.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class SamplingKDTreeBalancer : public KDTreeBalancer
    {
    public:
        ~SamplingKDTreeBalancer() override;

    protected:
        static const AxisAlignedBoundingBox geometryNodeBox(const GeometryNode& node);

        static const KDTreePlane
        sampleSplittingPlane(ASizeT axis, const AxisAlignedBoundingBox& bounding, const Float4& sample);

        static const KDTreePlane
        sampleSplittingPlane(ASizeT axis, const Float4& offset, const Float4& normalization, const Float4& sample);

        static const KDTreePlane
        sampleSplittingPlane(ASizeT axis, Float offset, Float normalization, Float sample);

        static const Float4 geometryNodeMinimumPredicate(const GeometryNode& node);

        static const Float4 geometryNodeMaximumPredicate(const GeometryNode& node);

        // the geometry's bounding boxes, in its order
        static std::vector<AxisAlignedBoundingBox> geometryNodeBoxes(const PGeometryNodeList& geometry);

        // the geometry by ascending minimum on the axis; equal ones stay in order
        static const PGeometryNodeList geometrySortByMinimum(ASizeT axis, const PGeometryNodeList& geometry);
    };
}
