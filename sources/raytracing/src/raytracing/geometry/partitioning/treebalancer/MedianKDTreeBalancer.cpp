#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "../../../../stdafx.h"

#include <cassert>

namespace raytracer
{
    MedianKDTreeBalancer::MedianKDTreeBalancer() noexcept : SamplingKDTreeBalancer()
    {
    }

    MedianKDTreeBalancer::~MedianKDTreeBalancer() = default;

    KDTreePlane MedianKDTreeBalancer::findSplitter(
        const KDTreeBuildParameters&, const ASizeT, const AxisAlignedBoundingBox& bounding,
        const PGeometryNodeList& geometry, const KDTreePlane*
    ) const
    {
        const Float4 boundingExtents = extents(bounding);
        const ASizeT maxAxis = argmax3(boundingExtents);
        const PGeometryNodeList sortedGeometry = geometrySortByMinimum(maxAxis, geometry);
        const ASizeT geometrySize = sortedGeometry.size();
        assert(geometrySize > 1);

        if (geometrySize & One<ASizeT>())
        {
            // the list's size is odd: the median is its middle element, of the index "geometrySize / 2" from 0
            return sampleSplittingPlane(
                maxAxis, bounding.minimum, boundingExtents,
                geometryNodeMinimumPredicate(*sortedGeometry[geometrySize >> 1])
            );
        }

        // the list's size is even: the median is the mean of its two middle elements, of the indices
        // "geometrySize / 2 - 1" and "geometrySize / 2" from 0
        const ASizeT geometrySizeHalf = geometrySize >> 1;
        const Float4 medianCoords = Half<Float>()
            * (geometryNodeMinimumPredicate(*sortedGeometry[geometrySizeHalf - One<ASizeT>()])
                + geometryNodeMinimumPredicate(*sortedGeometry[geometrySizeHalf]));

        return sampleSplittingPlane(maxAxis, bounding.minimum, boundingExtents, medianCoords);
    }
}