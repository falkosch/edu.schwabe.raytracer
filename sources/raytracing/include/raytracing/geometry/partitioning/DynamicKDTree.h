#pragma once

#include "KDTreeBalancer.h"

#include <cstdint>
#include <span>
#include <unordered_map>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A KD-tree that follows its geometry's moves without a full build each time. The traversers test the nodes' boxes,
    // not the planes that split them, so the tree stays valid like a bounding volume hierarchy: moved geometry leaves
    // its leaves, whose boxes shrink to what is left, and goes, whole, where it raises the tree's SAH cost the least
    // (Bittner et al. 2013, "Fast Insertion-Based Optimization of Bounding Volume Hierarchies"), as a leaf of its own
    // or into a leaf. The balancer builds the tree anew where the moves have made it too expensive, and where so much
    // moved at once that a build is the faster way.
    class DynamicKDTree
    {
    public:
        // how far the tree's SAH cost may grow over that of the last build
        static constexpr auto RebuildCostRatio = static_cast<Float>(1.25);

        // The share of the geometry beyond which moving it at once builds the tree anew. Of 8000 objects
        // (scene_benchmarks.cpp), an update takes 1 to 2 M cycles plus about 0.5 M per percent moved (12 to 13 M at a
        // quarter, 45 to 60 M for all), the object SAH's build 15 to 20 M whatever moved, and the rays visit no more
        // nodes in the built tree than in the updated one
        static constexpr auto RebuildMovedShare = static_cast<Float>(0.25);

        // How much geometry the balancer may leave in a leaf unsplit: less than in a mesh, as rays test objects one by
        // one, each in its own space, not in blocks
        static constexpr ASizeT MaxLeafSize = 2;

        // Builds the tree of the geometry (at least one node) with the balancer, which must outlive it.
        DynamicKDTree(const KDTreeBalancer& balancer, const PGeometryNodeList& geometry);

        ~DynamicKDTree();

        DynamicKDTree(const DynamicKDTree&) = delete;
        DynamicKDTree& operator=(const DynamicKDTree&) = delete;

        // Brings the tree to the current boundings of the geometry of it that moved or changed its form (the others'
        // must be as they were). Returns false where it built the tree anew.
        bool update(std::span<GeometryNode* const> moved);

        // what the traversers take
        [[nodiscard]] const KDTreeRoot& root() const noexcept;

        // The tree's SAH cost per that of the last build: what a ray costs in it, for rays through a space of the same
        // size and for rays through the root's box, whichever is larger
        [[nodiscard]] Float costRatio() const noexcept;

    private:
        // Where a search puts geometry best so far: a node (the turns from the root, bit i for level i, set for child
        // B), beside which it gets a leaf of its own, or a leaf that takes it in
        struct Position
        {
            Float cost{};
            std::uint64_t path{};
            ASizeT depth{};
            bool join{};
        };

        const KDTreeBalancer* balancer;

        PGeometryNodeList geometry;

        // what the balancer builds the tree by
        KDTreeBuildParameters parameters;

        // the cost of visiting an inner node, and the factor of the intersection costs
        Float traversalCost, intersectionCostFactor;

        // the tree as it changes, and its root's box
        KDTreeNode nodes;
        AxisAlignedBoundingBox bounding;

        // the geometry's boundings as the tree knows them
        std::unordered_map<const GeometryNode*, AxisAlignedBoundingBox> boundings;

        KDTreeRoot flat;

        // the tree's SAH cost now, and the cost and the root's surface area after the last build
        Float cost{}, builtCost{}, builtArea{};

        // Builds the tree of the geometry where it is now.
        void rebuild();

        // how many of the nodes aren't where the tree knows them
        [[nodiscard]] ASizeT countMoved(std::span<GeometryNode* const> candidates) const noexcept;

        // Moves the geometry in the tree to where it is now. Returns false where the tree got too deep to go on.
        [[nodiscard]] bool reinsert(std::span<GeometryNode* const> moved);

        // Takes the geometry out of the node's subtree and shrinks the boxes of what held it. A subtree left without
        // geometry is an empty leaf. Returns false where the subtree didn't hold it.
        [[nodiscard]] bool remove(
            KDTreeNode& node, AxisAlignedBoundingBox& nodeBounding, const GeometryNode* toRemove,
            const AxisAlignedBoundingBox& removedBounding
        ) const;

        // Puts the geometry where it raises the tree's SAH cost the least. depthLimit, which the tree's depth doesn't
        // exceed, grows with the tree.
        void insert(GeometryNode* toInsert, const AxisAlignedBoundingBox& insertedBounding, ASizeT& depthLimit);

        // Looks for a better position in the node's subtree; inheritedCost is what the larger boxes of the nodes above
        // cost.
        void findPosition(
            const KDTreeNode& node, const AxisAlignedBoundingBox& nodeBounding,
            const AxisAlignedBoundingBox& insertedBounding, Float insertedCost, Float inheritedCost, std::uint64_t path,
            ASizeT depth, Position& best
        ) const noexcept;

        // the cost of visiting the leaf
        [[nodiscard]] Float leafCost(const KDTreeNode& leaf) const noexcept;

        // the SAH cost of the node's subtree: the costs of its nodes by the surface areas of their boxes
        [[nodiscard]] Float treeCost(const KDTreeNode& node, const AxisAlignedBoundingBox& nodeBounding) const noexcept;
    };
}
