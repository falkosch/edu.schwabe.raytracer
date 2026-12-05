#include "raytracing/geometry/partitioning/treebalancer/SamplingKDTreeBalancer.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"

namespace raytracer
{
    SamplingKDTreeBalancer::~SamplingKDTreeBalancer() = default;

    AxisAlignedBoundingBox SamplingKDTreeBalancer::geometryNodeBox(const GeometryNode& node) noexcept
    {
        return node.includeInBounding(AxisAlignedBoundingBox());
    }

    Float4 SamplingKDTreeBalancer::geometryNodeMinimumPredicate(const GeometryNode& node) noexcept
    {
        return geometryNodeBox(node).minimum;
    }

    Float4 SamplingKDTreeBalancer::geometryNodeMaximumPredicate(const GeometryNode& node) noexcept
    {
        return geometryNodeBox(node).maximum;
    }

    PGeometryNodeList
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

    KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const AxisAlignedBoundingBox& bounding, const Float4& sample
    ) noexcept
    {
        return sampleSplittingPlane(axis, bounding.minimum, extents(bounding), sample);
    }

    KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const Float4& offset, const Float4& normalization, const Float4& sample
    ) noexcept
    {
        return sampleSplittingPlane(axis, offset[axis], normalization[axis], sample[axis]);
    }

    KDTreePlane SamplingKDTreeBalancer::sampleSplittingPlane(
        const ASizeT axis, const Float offset, const Float normalization, const Float sample
    ) noexcept
    {
        return KDTreePlane((sample - offset) / normalization, axis);
    }
}