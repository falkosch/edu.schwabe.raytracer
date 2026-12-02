#include "raytracing/geometry/partitioning/treebalancer/SamplingKDTreeBalancer.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"

namespace raytracer
{
    SamplingKDTreeBalancer::~SamplingKDTreeBalancer() = default;

    const AxisAlignedBoundingBox SamplingKDTreeBalancer::geometryNodeBox(const GeometryNode& node)
    {
        return node.includeInBounding(AxisAlignedBoundingBox());
    }

    const Float4 SamplingKDTreeBalancer::geometryNodeMinimumPredicate(const GeometryNode& node)
    {
        return geometryNodeBox(node).minimum;
    }

    const Float4 SamplingKDTreeBalancer::geometryNodeMaximumPredicate(const GeometryNode& node)
    {
        return geometryNodeBox(node).maximum;
    }

    std::vector<AxisAlignedBoundingBox> SamplingKDTreeBalancer::geometryNodeBoxes(const PGeometryNodeList& geometry)
    {
        std::vector<AxisAlignedBoundingBox> boxes;
        boxes.reserve(geometry.size());
        for (const auto* node : geometry)
        {
            boxes.push_back(geometryNodeBox(*node));
        }
        return boxes;
    }

    const PGeometryNodeList
    SamplingKDTreeBalancer::geometrySortByMinimum(const ASizeT axis, const PGeometryNodeList& geometry)
    {
        std::vector<IndexedValue> byMinimum;
        byMinimum.reserve(geometry.size());
        for (const auto* node : geometry)
        {
            byMinimum.emplace_back(geometryNodeMinimumPredicate(*node)[axis], byMinimum.size());
        }
        sortByValue(byMinimum);

        PGeometryNodeList sorted;
        sorted.reserve(geometry.size());
        for (const auto& node : byMinimum)
        {
            sorted.push_back(geometry[node.index]);
        }
        return sorted;
    }

    const KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const AxisAlignedBoundingBox& bounding, const Float4& sample
    )
    {
        return sampleSplittingPlane(axis, bounding.minimum, extents(bounding), sample);
    }

    const KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const Float4& offset, const Float4& normalization, const Float4& sample
    )
    {
        return sampleSplittingPlane(axis, offset[axis], normalization[axis], sample[axis]);
    }

    const KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const Float offset, const Float normalization, const Float sample
    )
    {
        return KDTreePlane((sample - offset) / normalization, axis);
    }
}