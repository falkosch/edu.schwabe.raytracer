#include "raytracing/geometry/partitioning/DynamicKDTree.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/partitioning/KDTreeNodeChildren.h"

#include <algorithm>
#include <cassert>
#include <intrin.h>
#include <limits>
#include <logging.h>

static const auto Log = logging::scope("KDTree");

namespace raytracer
{
    namespace
    {
        AxisAlignedBoundingBox boundingOf(const GeometryNode& geometry) noexcept
        {
            return geometry.includeInBounding(AxisAlignedBoundingBox());
        }

        [[nodiscard]] bool isEmpty(const KDTreeNode& node) noexcept
        {
            return !node.children && !node.isNonEmptyLeaf();
        }

        // Makes the node the other one, which may lie in the node's subtree.
        void replace(KDTreeNode& node, KDTreeNode& by) noexcept
        {
            auto geometryNodes = std::move(by.geometryNodes);
            auto children = std::move(by.children);
            node.geometryNodes = std::move(geometryNodes);
            node.children = std::move(children);
        }
    }

    DynamicKDTree::DynamicKDTree(const KDTreeBalancer& balancerIn, const PGeometryNodeList& geometryIn)
        : balancer(&balancerIn), geometry(geometryIn), parameters(KDTreeBalancer::buildParameters(geometryIn.size()))
    {
        assert(!geometry.empty());
        parameters.maxNodesSize = MaxLeafSize;
        traversalCost = x(parameters.costParameters);
        intersectionCostFactor = y(parameters.costParameters);

        rebuild();
    }

    DynamicKDTree::~DynamicKDTree() = default;

    bool DynamicKDTree::update(const std::span<GeometryNode* const> moved)
    {
        const auto cycles0 = __rdtsc();

        if (static_cast<Float>(countMoved(moved)) > RebuildMovedShare * static_cast<Float>(geometry.size()))
        {
            Log.info([] { return "Building the KD-tree anew: much of its geometry moved"; });
            rebuild();
            return false;
        }
        if (!reinsert(moved))
        {
            Log.info([] { return "Building the KD-tree anew: the updates made it too deep"; });
            rebuild();
            return false;
        }
        cost = treeCost(nodes, bounding);
        if (costRatio() > RebuildCostRatio)
        {
            Log.info([r = costRatio()]
            {
                return "Building the KD-tree anew: its SAH cost is " + std::to_string(r) + " times the last build's";
            });
            rebuild();
            return false;
        }
        flat.assign(nodes, bounding);

        const auto cycles1 = __rdtsc();
        Log.info([n = moved.size(), c = cycles1 - cycles0, r = costRatio()]
        {
            return "Updated KD-tree for " + std::to_string(n) + " moved nodes in " + std::to_string(c) +
                " cycles, its SAH cost is " + std::to_string(r) + " times the last build's";
        });
        return true;
    }

    const KDTreeRoot& DynamicKDTree::root() const noexcept
    {
        return flat;
    }

    Float DynamicKDTree::costRatio() const noexcept
    {
        // without an extent, a tree costs nothing
        constexpr auto Least = std::numeric_limits<Float>::min();
        return std::max(
            cost / std::max(builtCost, Least), cost * builtArea / std::max(builtCost * surfaceArea(bounding), Least)
        );
    }

    void DynamicKDTree::rebuild()
    {
        boundings.reserve(geometry.size());
        for (const auto* node : geometry)
        {
            boundings.insert_or_assign(node, boundingOf(*node));
        }
        balancer->build(geometry, parameters, nodes, flat);
        bounding = flat.rootBounding;
        cost = builtCost = treeCost(nodes, bounding);
        builtArea = surfaceArea(bounding);
    }

    ASizeT DynamicKDTree::countMoved(const std::span<GeometryNode* const> candidates) const noexcept
    {
        auto count = Zero<ASizeT>();
        for (const auto* node : candidates)
        {
            const auto known = boundings.find(node);
            assert(known != boundings.end());
            if (known == boundings.end())
            {
                // not in the tree: nothing of it moves there
                continue;
            }
            const auto current = boundingOf(*node);
            count += allTrue3((known->second.minimum == current.minimum) & (known->second.maximum == current.maximum))
                ? Zero<ASizeT>()
                : One<ASizeT>();
        }
        return count;
    }

    bool DynamicKDTree::reinsert(const std::span<GeometryNode* const> moved)
    {
        auto depthLimit = nodes.depth();
        for (auto* node : moved)
        {
            const auto known = boundings.find(node);
            assert(known != boundings.end());
            if (known == boundings.end())
            {
                continue;
            }
            const auto current = boundingOf(*node);
            if (allTrue3((known->second.minimum == current.minimum) & (known->second.maximum == current.maximum)))
            {
                continue;
            }

            // an insertion adds one level at most
            if (depthLimit >= KDTreeRoot::MaxDepth)
            {
                depthLimit = nodes.depth();
                if (depthLimit >= KDTreeRoot::MaxDepth)
                {
                    return false;
                }
            }
            // the tree holds all geometry it knows
            [[maybe_unused]] const auto removed = remove(nodes, bounding, node, known->second);
            assert(removed);
            insert(node, current, depthLimit);
            known->second = current;
        }
        return true;
    }

    bool DynamicKDTree::remove(
        KDTreeNode& node, AxisAlignedBoundingBox& nodeBounding, const GeometryNode* const toRemove,
        const AxisAlignedBoundingBox& removedBounding
    ) const
    {
        if (!overlaps(nodeBounding, removedBounding))
        {
            return false;
        }

        if (!node.children)
        {
            auto& leafGeometry = *node.geometryNodes;
            const auto position = std::ranges::find(leafGeometry, toRemove);
            if (position == leafGeometry.cend())
            {
                return false;
            }
            leafGeometry.erase(position);
            if (!leafGeometry.empty())
            {
                // By the boundings the tree knows: the rest may have moved, too, and is still to be found where it was.
                // The leaf may hold a part of its geometry only, so its box can't grow.
                auto rest = AxisAlignedBoundingBox();
                for (const auto* other : leafGeometry)
                {
                    rest = extendBy(rest, boundings.find(other)->second);
                }
                nodeBounding = clamp(nodeBounding, rest);
            }
            return true;
        }

        auto& children = *node.children;
        const auto removedFromA = remove(children.childA, children.boundingA, toRemove, removedBounding);
        const auto removedFromB = remove(children.childB, children.boundingB, toRemove, removedBounding);
        if (!removedFromA && !removedFromB)
        {
            return false;
        }
        if (isEmpty(children.childA))
        {
            nodeBounding = children.boundingB;
            replace(node, children.childB);
        }
        else if (isEmpty(children.childB))
        {
            nodeBounding = children.boundingA;
            replace(node, children.childA);
        }
        else
        {
            nodeBounding = extendBy(children.boundingA, children.boundingB);
        }
        return true;
    }

    void DynamicKDTree::insert(
        GeometryNode* const toInsert, const AxisAlignedBoundingBox& insertedBounding, ASizeT& depthLimit
    )
    {
        if (isEmpty(nodes))
        {
            nodes.geometryNodes = std::make_unique<PGeometryNodeList>(One<ASizeT>(), toInsert);
            bounding = insertedBounding;
            return;
        }

        auto position = Position{std::numeric_limits<Float>::max()};
        findPosition(
            nodes, bounding, insertedBounding, toInsert->getIndividualIntersectionCosts(), Zero<Float>(),
            std::uint64_t{0}, Zero<ASizeT>(), position
        );

        auto* node = &nodes;
        auto* nodeBounding = &bounding;
        for (auto level = Zero<ASizeT>(); level < position.depth; ++level)
        {
            *nodeBounding = extendBy(*nodeBounding, insertedBounding);
            auto& children = *node->children;
            const auto toB = ((position.path >> level) & 1) != 0;
            node = toB ? &children.childB : &children.childA;
            nodeBounding = toB ? &children.boundingB : &children.boundingA;
        }

        if (position.join)
        {
            node->geometryNodes->push_back(toInsert);
        }
        else
        {
            // the levels below an inner node aren't counted
            depthLimit = node->children ? depthLimit + One<ASizeT>()
                                        : std::max(depthLimit, position.depth + Two<ASizeT>());

            auto children = std::make_unique<KDTreeNodeChildren>();
            children->boundingA = *nodeBounding;
            replace(children->childA, *node);
            children->boundingB = insertedBounding;
            children->childB.geometryNodes = std::make_unique<PGeometryNodeList>(One<ASizeT>(), toInsert);
            node->children = std::move(children);
        }
        *nodeBounding = extendBy(*nodeBounding, insertedBounding);
    }

    void DynamicKDTree::findPosition(
        const KDTreeNode& node, const AxisAlignedBoundingBox& nodeBounding,
        const AxisAlignedBoundingBox& insertedBounding, const Float insertedCost, const Float inheritedCost,
        const std::uint64_t path, const ASizeT depth, Position& best
    ) const noexcept
    {
        const auto area = surfaceArea(nodeBounding);
        const auto grownArea = surfaceArea(extendBy(nodeBounding, insertedBounding));
        const auto insertedArea = surfaceArea(insertedBounding);

        // a new inner node in this one's place, with this one and a leaf of its own as children
        const auto besideCost = inheritedCost + traversalCost * grownArea
            + intersectionCostFactor * insertedArea * (One<Float>() + insertedCost);
        if (besideCost < best.cost)
        {
            best = Position{besideCost, path, depth, false};
        }

        if (!node.children)
        {
            const auto ownCost = leafCost(node);
            const auto joinCost =
                inheritedCost + grownArea * (ownCost + intersectionCostFactor * insertedCost) - area * ownCost;
            if (joinCost < best.cost)
            {
                best = Position{joinCost, path, depth, true};
            }
            return;
        }

        // Wherever it goes below, this node grows, and the rays through its box test it.
        const auto childrensCost = inheritedCost + traversalCost * (grownArea - area);
        if (childrensCost + intersectionCostFactor * insertedArea * insertedCost >= best.cost)
        {
            return;
        }

        const auto& children = *node.children;
        const auto growthOf = [&](const AxisAlignedBoundingBox& box)
        {
            return surfaceArea(extendBy(box, insertedBounding)) - surfaceArea(box);
        };
        const auto pathToB = path | (std::uint64_t{1} << depth);
        const auto searchA = [&]
        {
            findPosition(children.childA, children.boundingA, insertedBounding, insertedCost, childrensCost, path,
                         depth + One<ASizeT>(), best);
        };
        const auto searchB = [&]
        {
            findPosition(children.childB, children.boundingB, insertedBounding, insertedCost, childrensCost, pathToB,
                         depth + One<ASizeT>(), best);
        };
        // the child that grows less first: what it offers prunes the other one
        if (growthOf(children.boundingA) <= growthOf(children.boundingB))
        {
            searchA();
            searchB();
        }
        else
        {
            searchB();
            searchA();
        }
    }

    Float DynamicKDTree::leafCost(const KDTreeNode& leaf) const noexcept
    {
        auto costs = One<Float>();
        for (const auto* node : *leaf.geometryNodes)
        {
            costs += node->getIndividualIntersectionCosts();
        }
        return intersectionCostFactor * costs;
    }

    Float DynamicKDTree::treeCost(const KDTreeNode& node, const AxisAlignedBoundingBox& nodeBounding) const noexcept
    {
        const auto area = surfaceArea(nodeBounding);
        if (!node.children)
        {
            return area * leafCost(node);
        }
        const auto& children = *node.children;
        return area * traversalCost + treeCost(children.childA, children.boundingA)
            + treeCost(children.childB, children.boundingB);
    }
}
