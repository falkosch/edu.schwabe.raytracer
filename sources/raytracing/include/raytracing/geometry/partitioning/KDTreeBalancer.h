#pragma once

#include "GeometryNode.h"
#include "KDTreeBuildParameters.h"
#include "KDTreeNode.h"
#include "KDTreeRoot.h"

#include <memory>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class KDTreeBalancer
    {
    protected:
        // a node to be built down to its leaves: its geometry lies in the node
        struct Subtree
        {
            AxisAlignedBoundingBox bounding;
            KDTreeNode* node{};
            ASizeT treeDepth{};
            // the split that made the node, unless it is the root or split without a plane
            KDTreePlane parentSplitter;
        };

        // the geometry's bounding boxes, in its order
        [[nodiscard]] static std::vector<AxisAlignedBoundingBox> geometryNodeBoxes(const PGeometryNodeList& geometry);

    private:
        void build(const KDTreeBuildParameters& parameters, const Subtree& root) const;

        void buildSubtree(const KDTreeBuildParameters& parameters, const Subtree& subtree) const;

        // Grows the subtree's node by two children; false where it stays a leaf.
        [[nodiscard]] virtual bool split(
            const KDTreeBuildParameters& parameters, Subtree subtree, Subtree& childA, Subtree& childB
        ) const = 0;

    public:
        virtual ~KDTreeBalancer();

        // nullptr without geometry
        [[nodiscard]] virtual std::unique_ptr<KDTreeRoot> build(const PGeometryNodeList& rootGeometry) const;

        // The same by other parameters for at least one geometry node, keeping the pointer-based tree that rootOut is
        // flattened from. Both trees get new content.
        void build(
            const PGeometryNodeList& rootGeometry, const KDTreeBuildParameters& parameters, KDTreeNode& nodes,
            KDTreeRoot& rootOut
        ) const;

        // the parameters of a tree of that much geometry, with leaves for meshes, whose facets are tested in blocks
        [[nodiscard]] static KDTreeBuildParameters buildParameters(ASizeT geometrySize) noexcept;

        [[nodiscard]] static bool isTerminal(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry
        ) noexcept;

        // true if keeping the node as a leaf is at most as expensive as the split
        [[nodiscard]] static bool isTerminalPostCheck(
            const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
            const AxisAlignedBoundingBox& rightBounding, const PGeometryNodeList& leftGeometry,
            const PGeometryNodeList& rightGeometry
        ) noexcept;

        [[nodiscard]] static Float calculateSplitCost(
            const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& parentBounding,
            const AxisAlignedBoundingBox& leftBounding, const AxisAlignedBoundingBox& rightBounding,
            const PGeometryNodeList& leftGeometry, const PGeometryNodeList& rightGeometry
        ) noexcept;

        [[nodiscard]] static Float
        calculateLeafCost(const KDTreeBuildParameters& parameters, const PGeometryNodeList& geometry) noexcept;
    };
}
