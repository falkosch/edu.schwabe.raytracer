#include "raytracing/geometry/partitioning/PlaneKDTreeBalancer.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/partitioning/KDTreeNodeChildren.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <vector>

namespace raytracer
{
    namespace
    {
        // from how much geometry on a node's overlap tests run in parallel (the top nodes, outside a parallel region)
        constexpr int ParallelSortSize = 4096;
    }

    PlaneKDTreeBalancer::~PlaneKDTreeBalancer() = default;

    bool PlaneKDTreeBalancer::split(
        const KDTreeBuildParameters& parameters, Subtree subtree, Subtree& childA, Subtree& childB
    ) const
    {
        const PGeometryNodeList& geometry = *subtree.node->geometryNodes;
        assert(!geometry.empty());

        // check termination-conditions by balancer
        while (!isTerminal(parameters, subtree.treeDepth, subtree.bounding, geometry))
        {
            // let the balancer find a split-plane
            const auto splitter = findSplitter(
                parameters, subtree.treeDepth, subtree.bounding, geometry,
                subtree.treeDepth > Zero<ASizeT>() ? &subtree.parentSplitter : nullptr
            );
            AxisAlignedBoundingBox leftBounding, rightBounding;
            KDTreeBounding::split(splitter, subtree.bounding, leftBounding, rightBounding);

            // sort geometry to left and right bounding
            std::unique_ptr<PGeometryNodeList> leftGeometry, rightGeometry;
            sort(geometry, leftBounding, rightBounding, leftGeometry, rightGeometry);

            // optimization: shrink bounding boxes to primitives and clamp them to the original sizes
            leftBounding = clamp(leftBounding, KDTreeBounding::findMinimumBoundingOfGeometry(*leftGeometry));
            rightBounding = clamp(rightBounding, KDTreeBounding::findMinimumBoundingOfGeometry(*rightGeometry));

            // The splitter search counts the geometry by its bounding boxes, the sort tests the exact overlap with each
            // side. So a side can end up empty, when its geometry only crosses that side's bounding outside the parent
            // bounding. Such a split separates nothing, but the other side holds all the geometry in a tighter
            // bounding: continue with that one instead of growing an empty child.
            const ASizeT treeDepthNext = subtree.treeDepth + One<ASizeT>();
            if (leftGeometry->empty() || rightGeometry->empty())
            {
                subtree.bounding = leftGeometry->empty() ? rightBounding : leftBounding;
                subtree.treeDepth = treeDepthNext;
                subtree.parentSplitter = splitter;
                continue;
            }

            // post-check the termination-conditions again
            if (isTerminalPostCheck(
                parameters, subtree.bounding, geometry, leftBounding, rightBounding, *leftGeometry, *rightGeometry
            ))
            {
                return false;
            }

            // grow tree by new children
            auto& node = *subtree.node;
            node.grow(leftBounding, std::move(leftGeometry), rightBounding, std::move(rightGeometry));
            childA = Subtree{leftBounding, &node.children->childA, treeDepthNext, splitter};
            childB = Subtree{rightBounding, &node.children->childB, treeDepthNext, splitter};
            return true;
        }
        return false;
    }

    void PlaneKDTreeBalancer::sort(
        const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
        const AxisAlignedBoundingBox& rightBounding, std::unique_ptr<PGeometryNodeList>& leftGeometry,
        std::unique_ptr<PGeometryNodeList>& rightGeometry
    )
    {
        constexpr std::uint8_t Left = 1, Right = 2;

        const int geometrySize = static_cast<int>(geometry.size());
        std::vector<std::uint8_t> sides(geometry.size());

#pragma omp parallel for if (geometrySize >= ParallelSortSize)
        for (int i = Zero<int>(); i < geometrySize; ++i)
        {
            const GeometryNode* const geometryNode = geometry[static_cast<ASizeT>(i)];
            auto& side = sides[static_cast<ASizeT>(i)];

            // Ask the geometryNode to test for an overlap with one of the two bounds
            if (geometryNode->overlaps(leftBounding))
            {
                side |= Left;
            }
            if (geometryNode->overlaps(rightBounding))
            {
                side |= Right;
            }

            // For overlap-test-algorithms, which are not robust enough, we fall back to
            // simple AABB overlap tests to not lose any geometry due to falsy
            // overlap-test results. That is of course not optimal and causes an
            // unnecessarily deep tree due to more splits. Make sure the tree depth is
            // finite or use the SAH balancers, which will early stop too many splits
            // when traversal costs exceed the intersection costs.
            if (side == 0)
            {
                const AxisAlignedBoundingBox aabb = geometryNode->includeInBounding(AxisAlignedBoundingBox());
                if (overlaps(aabb, leftBounding))
                {
                    side |= Left;
                }
                if (overlaps(aabb, rightBounding))
                {
                    side |= Right;
                }
            }

            assert(side != 0);
        }

        const auto onSide = [&](const std::uint8_t side)
        {
            auto result = std::make_unique<PGeometryNodeList>();
            result->reserve(static_cast<ASizeT>(std::count_if(sides.cbegin(), sides.cend(), [side](const auto s)
            {
                return (s & side) != 0;
            })));
            for (auto i = Zero<ASizeT>(); i < geometry.size(); ++i)
            {
                if ((sides[i] & side) != 0)
                {
                    result->push_back(geometry[i]);
                }
            }
            return result;
        };
        leftGeometry = onSide(Left);
        rightGeometry = onSide(Right);
    }
}
