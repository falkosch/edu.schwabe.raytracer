#include "raytracing/geometry/partitioning/KDTreeBalancer.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/partitioning/KDTreeNodeChildren.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <intrin.h>
#include <iterator>
#include <logging.h>
#include <numeric>
#include <omp.h>
#include <sstream>

static const auto Log = logging::scope("KDTree");

namespace raytracer
{
    namespace
    {
        // from how much geometry on the threads build the tree together
        constexpr ASizeT ParallelBuildSize = 1024;

        // how many subtrees of equal size each thread gets, so that uneven ones spread evenly
        constexpr ASizeT SubtreesPerThread = 8;

        // subtrees of up to this much geometry aren't worth handing to another thread
        constexpr ASizeT SmallSubtreeSize = 64;
    }

    KDTreeBalancer::~KDTreeBalancer() = default;

    bool KDTreeBalancer::isTerminal(
        const KDTreeBuildParameters& parameters, const ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
        const PGeometryNodeList& geometry
    ) noexcept
    {
        if (treeDepth >= parameters.maxTreeDepth)
        {
            return true;
        }
        if (geometry.size() <= parameters.maxNodesSize)
        {
            return true;
        }
        return anyTrue3(extents(bounding) < Epsilon<Float4>());
    }

    bool KDTreeBalancer::isTerminalPostCheck(
        const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& parentBounding,
        const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
        const AxisAlignedBoundingBox& rightBounding, const PGeometryNodeList& leftGeometry,
        const PGeometryNodeList& rightGeometry
    ) noexcept
    {
        // Children small enough to be leaves don't prevent the split: maxNodesSize is the maximum leaf size.
        return calculateLeafCost(parameters, geometry)
            <= calculateSplitCost(parameters, parentBounding, leftBounding, rightBounding, leftGeometry, rightGeometry);
    }

    KDTreeBuildParameters KDTreeBalancer::buildParameters(const ASizeT geometrySize) noexcept
    {
        auto parameters = KDTreeBuildParameters();
        parameters.costParameters = Float4(static_cast<Float>(4.68375), One<Float>());
        parameters.maxNodesSize = ASizeT{16};
        parameters.maxTreeDepth =
            ASizeT{1}
            + static_cast<ASizeT>(
                static_cast<Float>(1.1) * logN(static_cast<Float>(geometrySize + ASizeT{1}), Two<Float>())
            );
        return parameters;
    }

    std::unique_ptr<KDTreeRoot> KDTreeBalancer::build(const PGeometryNodeList& rootGeometry) const
    {
        if (rootGeometry.empty())
        {
            return nullptr;
        }
        auto root = std::make_unique<KDTreeRoot>();
        auto nodes = KDTreeNode();
        build(rootGeometry, buildParameters(rootGeometry.size()), nodes, *root);
        return root;
    }

    void KDTreeBalancer::build(
        const PGeometryNodeList& rootGeometry, const KDTreeBuildParameters& parameters, KDTreeNode& nodes,
        KDTreeRoot& rootOut
    ) const
    {
        assert(!rootGeometry.empty());
        const auto bounding = KDTreeBounding::findMinimumBoundingOfGeometry(rootGeometry);

        const auto cycles0 = __rdtsc();

        // build with heap-allocated nodes first (the final size is unknown), then copy into the flat arrays
        nodes.clear();
        nodes.geometryNodes = std::make_unique<PGeometryNodeList>(rootGeometry);
        build(parameters, Subtree{&nodes, bounding, Zero<ASizeT>(), KDTreePlane()});
        rootOut.assign(nodes, bounding);

        const auto cycles1 = __rdtsc();
        Log.info([n = rootGeometry.size(), c = cycles1 - cycles0]
        {
            return "Built KD-tree for " + std::to_string(n) + " nodes in " + std::to_string(c) + " cycles";
        });
    }

    void KDTreeBalancer::build(const KDTreeBuildParameters& parameters, const Subtree& root) const
    {
        const auto size = root.node->geometryNodes->size();
        if (size < ParallelBuildSize)
        {
            buildSubtree(parameters, root);
            return;
        }

        // level by level, the nodes of a level in parallel; a thread builds small subtrees at once
        const auto subtreeSize =
            std::max(size / (SubtreesPerThread * static_cast<ASizeT>(omp_get_max_threads())), SmallSubtreeSize);
        std::vector<Subtree> level{root}, next;
        while (!level.empty())
        {
            const auto levelSize = static_cast<int>(level.size());
            next.assign(level.size() * 2, Subtree());

#pragma omp parallel for schedule(dynamic, 1) if (levelSize > 1)
            for (int i = Zero<int>(); i < levelSize; ++i)
            {
                const auto index = static_cast<ASizeT>(i);
                const auto& subtree = level[index];
                if (subtree.node->geometryNodes->size() <= subtreeSize)
                {
                    buildSubtree(parameters, subtree);
                }
                else
                {
                    // where the node stays a leaf, the two subtrees are left without nodes
                    (void)split(parameters, subtree, next[index * 2], next[index * 2 + One<ASizeT>()]);
                }
            }

            // the next level are the nodes that were split off
            level.clear();
            std::copy_if(next.cbegin(), next.cend(), std::back_inserter(level), [](const Subtree& subtree)
            {
                return subtree.node != nullptr;
            });
        }
    }

    void KDTreeBalancer::buildSubtree(const KDTreeBuildParameters& parameters, const Subtree& subtree) const
    {
        Subtree childA, childB;
        if (split(parameters, subtree, childA, childB))
        {
            buildSubtree(parameters, childA);
            buildSubtree(parameters, childB);
        }
    }

    std::vector<AxisAlignedBoundingBox> KDTreeBalancer::geometryNodeBoxes(const PGeometryNodeList& geometry)
    {
        std::vector<AxisAlignedBoundingBox> boxes;
        boxes.reserve(geometry.size());
        for (const auto* node : geometry)
        {
            boxes.push_back(node->includeInBounding(AxisAlignedBoundingBox()));
        }
        return boxes;
    }

    Float KDTreeBalancer::calculateSplitCost(
        const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& parentBounding,
        const AxisAlignedBoundingBox& leftBounding, const AxisAlignedBoundingBox& rightBounding,
        const PGeometryNodeList& leftGeometry, const PGeometryNodeList& rightGeometry
    ) noexcept
    {
        // based on: Wald and Havran, "On building fast kd-Trees for Ray Tracing, and on doing that in O(N log N)", 2006
        // x = number of geometry nodes in left bounding
        // y = ... right bounding
        // z = w = 0
        // const Float4 TleftAndRight = convert<Float4>(Size2(leftGeometry.size(), rightGeometry.size()));

        // alternative uses the actual summed up intersection costs of each individual
        //
        // note that the following loops cannot be reduced to the expression: xCosts = x.size() *
        // x[0]->getIndividualIntersectionCosts() because getIndividualIntersectionCosts() may not be constant over all
        // entries in the geometryNodeLists, f.e. for the scene object lists
        const Float leftCosts = std::accumulate(
            leftGeometry.cbegin(), leftGeometry.cend(), One<Float>(),
            [](const Float accLeftCosts, auto geometryNode)
            {
                return accLeftCosts + geometryNode->getIndividualIntersectionCosts();
            }
        );
        const Float rightCosts = std::accumulate(
            rightGeometry.cbegin(), rightGeometry.cend(), One<Float>(),
            [](const Float accRightCosts, auto geometryNode)
            {
                return accRightCosts + geometryNode->getIndividualIntersectionCosts();
            }
        );
        const auto TleftAndRight = Float4(leftCosts, rightCosts);

        // x = surface area of left bounding after split
        // y = ... right bounding ...
        // z = w = 0
        const auto SAleftAndRight = Float4(surfaceArea(leftBounding), surfaceArea(rightBounding));

        // post-factorization of the intersection costs
        const Float4 intersectionCostFactor = yyyy(parameters.costParameters / surfaceArea(parentBounding));

        // overall costs for testing left and right bounding
        const Float4 testingLeavesCost = intersectionCostFactor * SAleftAndRight * TleftAndRight;
        // A side can have a zero surface area: its bounding is clamped to the bounding box of its geometry, which may
        // meet the side only along a line.
        assert(allTrue(xyxy(testingLeavesCost) >= Zero<Float4>()));

        // summed up costs for splitting parent bounding into given left and right bounding with given left and right
        // geometries
        const Float splitCost = x(parameters.costParameters + testingLeavesCost + yyyy(testingLeavesCost));
        assert(splitCost > Zero<Float>());

        return splitCost;
    }

    Float KDTreeBalancer::calculateLeafCost(
        const KDTreeBuildParameters& parameters, const PGeometryNodeList& geometry
    ) noexcept
    {
        const Float costs =
            std::accumulate(geometry.cbegin(), geometry.cend(), One<Float>(),
                            [](const Float accCosts, auto geometryNode)
                            {
                                return accCosts + geometryNode->getIndividualIntersectionCosts();
                            });
        return y(parameters.costParameters) * costs;
    }
}
