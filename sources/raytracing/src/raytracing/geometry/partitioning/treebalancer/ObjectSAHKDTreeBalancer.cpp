#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/partitioning/KDTreeNodeChildren.h"
#include "raytracing/geometry/partitioning/treebalancer/sort_by_value.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <limits>
#include <vector>

namespace raytracer
{
    namespace
    {
        // from how much geometry on the axes are searched in parallel (the top nodes, outside a parallel region)
        constexpr ASizeT ParallelSearchSize = 4096;

        // The geometry in the order of its centers on an axis: the first sizeA nodes go to child A, the others to child
        // B. The cost is the sum of the children's intersection costs by their boxes' surface areas.
        struct ObjectSplit
        {
            Float cost{std::numeric_limits<Float>::max()};
            ASizeT sizeA{};
            std::vector<IndexedValue> order;
        };

        // the split on the axis that costs the least; of equally cheap ones, the one with the smallest child A
        [[nodiscard]] ObjectSplit findSplit(
            const ASizeT axis, const std::vector<AxisAlignedBoundingBox>& boxes, const std::vector<Float>& costs
        )
        {
            const auto size = boxes.size();
            auto best = ObjectSplit();
            best.order.resize(size);
            for (auto i = Zero<ASizeT>(); i < size; ++i)
            {
                best.order[i] = IndexedValue(center(boxes[i])[axis], i);
            }
            sortByValue(best.order);

            // what child B costs that starts with the node
            std::vector<Float> costsB(size);
            auto box = AxisAlignedBoundingBox();
            auto cost = One<Float>();
            for (auto i = size; i-- > One<ASizeT>();)
            {
                const auto node = best.order[i].index;
                box = extendBy(box, boxes[node]);
                cost += costs[node];
                costsB[i] = surfaceArea(box) * cost;
            }

            box = AxisAlignedBoundingBox();
            cost = One<Float>();
            for (auto sizeA = One<ASizeT>(); sizeA < size; ++sizeA)
            {
                const auto node = best.order[sizeA - One<ASizeT>()].index;
                box = extendBy(box, boxes[node]);
                cost += costs[node];
                if (const auto splitCost = surfaceArea(box) * cost + costsB[sizeA]; splitCost < best.cost)
                {
                    best.cost = splitCost;
                    best.sizeA = sizeA;
                }
            }
            return best;
        }
    }

    ObjectSAHKDTreeBalancer::~ObjectSAHKDTreeBalancer() = default;

    bool ObjectSAHKDTreeBalancer::split(
        const KDTreeBuildParameters& parameters, const Subtree subtree, Subtree& childA, Subtree& childB
    ) const
    {
        const PGeometryNodeList& geometry = *subtree.node->geometryNodes;
        const auto size = geometry.size();
        assert(size > Zero<ASizeT>());

        // Not by the parameters' depth: the splits leave no geometry on both sides, so they end by themselves. The
        // children's depth, counted in nodes, has to fit the traversal stacks.
        if (size <= parameters.maxNodesSize || subtree.treeDepth + Two<ASizeT>() > KDTreeRoot::MaxDepth)
        {
            return false;
        }

        const auto boxes = geometryNodeBoxes(geometry);
        std::vector<Float> costs(size);
        std::ranges::transform(geometry, costs.begin(), [](const GeometryNode* const node)
        {
            return node->getIndividualIntersectionCosts();
        });

        std::array<ObjectSplit, 3> splits;
#pragma omp parallel for schedule(static, 1) if (size >= ParallelSearchSize)
        for (int axis = Zero<int>(); axis < 3; ++axis)
        {
            splits[static_cast<ASizeT>(axis)] = findSplit(static_cast<ASizeT>(axis), boxes, costs);
        }
        const auto& [bestCost, bestSizeA, bestOrder] = *std::ranges::min_element(splits, {}, &ObjectSplit::cost);

        // not where a leaf costs at most as much; boxes without an area cost nothing either way
        const auto area = surfaceArea(subtree.bounding);
        if (const auto splitCost = x(parameters.costParameters) * area + y(parameters.costParameters) * bestCost;
            calculateLeafCost(parameters, geometry) * area <= splitCost)
        {
            return false;
        }

        auto geometryA = std::make_unique<PGeometryNodeList>(), geometryB = std::make_unique<PGeometryNodeList>();
        geometryA->reserve(bestSizeA);
        geometryB->reserve(size - bestSizeA);
        auto boundingA = AxisAlignedBoundingBox(), boundingB = AxisAlignedBoundingBox();
        for (auto i = Zero<ASizeT>(); i < size; ++i)
        {
            const auto node = bestOrder[i].index;
            const auto toA = i < bestSizeA;
            auto& bounding = toA ? boundingA : boundingB;
            bounding = extendBy(bounding, boxes[node]);
            (toA ? geometryA : geometryB)->push_back(geometry[node]);
        }

        subtree.node->grow(boundingA, std::move(geometryA), boundingB, std::move(geometryB));
        const auto childDepth = subtree.treeDepth + One<ASizeT>();
        childA = Subtree{boundingA, &subtree.node->children->childA, childDepth, KDTreePlane()};
        childB = Subtree{boundingB, &subtree.node->children->childB, childDepth, KDTreePlane()};
        return true;
    }
}
