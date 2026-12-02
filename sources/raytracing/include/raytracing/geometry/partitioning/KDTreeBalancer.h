#pragma once

#include "GeometryNode.h"
#include "KDTreeBuildParameters.h"
#include "KDTreeNode.h"
#include "KDTreeRoot.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    class KDTreeBalancer
    {
        // a node to be built down to its leaves: its geometry lies in the node
        struct Subtree
        {
            KDTreeNode* node{};
            AxisAlignedBoundingBox bounding;
            ASizeT treeDepth{};
            // the split that made the node, unless it is the root
            KDTreePlane parentSplitter;
        };

        void build(const KDTreeBuildParameters& parameters, const Subtree& root) const;

        void buildSubtree(const KDTreeBuildParameters& parameters, const Subtree& subtree) const;

        // Grows the subtree's node by two children; false where it stays a leaf.
        bool split(const KDTreeBuildParameters& parameters, Subtree subtree, Subtree& childA, Subtree& childB) const;

        // the geometry that overlaps the left and the right bounding, in its order
        static void sort(
            const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
            const AxisAlignedBoundingBox& rightBounding, std::unique_ptr<PGeometryNodeList>& leftGeometry,
            std::unique_ptr<PGeometryNodeList>& rightGeometry
        );

        virtual const KDTreePlane findSplitter(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const KDTreePlane* parentSplitter
        ) const = 0;

    public:
        virtual ~KDTreeBalancer();

        // nullptr without geometry
        virtual std::unique_ptr<KDTreeRoot> build(const PGeometryNodeList& rootGeometry) const;

        // The same by other parameters for at least one geometry node, keeping the pointer-based tree that rootOut is
        // flattened from. Both trees get new content.
        void build(
            const PGeometryNodeList& rootGeometry, const KDTreeBuildParameters& parameters, KDTreeNode& nodes,
            KDTreeRoot& rootOut
        ) const;

        // the parameters of a tree of that much geometry, with leaves for meshes, whose facets are tested in blocks
        static KDTreeBuildParameters buildParameters(ASizeT geometrySize);

        static bool isTerminal(
            const KDTreeBuildParameters& parameters, ASizeT treeDepth, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry
        );

        // true if keeping the node as a leaf is at most as expensive as the split
        static bool isTerminalPostCheck(
            const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& bounding,
            const PGeometryNodeList& geometry, const AxisAlignedBoundingBox& leftBounding,
            const AxisAlignedBoundingBox& rightBounding, const PGeometryNodeList& leftGeometry,
            const PGeometryNodeList& rightGeometry
        );

        static Float calculateSplitCost(
            const KDTreeBuildParameters& parameters, const AxisAlignedBoundingBox& parentBounding,
            const AxisAlignedBoundingBox& leftBounding, const AxisAlignedBoundingBox& rightBounding,
            const PGeometryNodeList& leftGeometry, const PGeometryNodeList& rightGeometry
        );

        static Float calculateLeafCost(const KDTreeBuildParameters& parameters, const PGeometryNodeList& geometry);
    };
}
