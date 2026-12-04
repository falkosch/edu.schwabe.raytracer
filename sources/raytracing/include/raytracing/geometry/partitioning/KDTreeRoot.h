#pragma once

#include "GeometryNode.h"
#include "KDTreeBuildParameters.h"
#include "KDTreeChildBoundings.h"
#include "KDTreeChildLinks.h"
#include "KDTreeLeaf.h"
#include "KDTreeLink.h"
#include "KDTreeNode.h"
#include "KDTreeWideNode.h"

#include <vector>

namespace raytracer
{
    using namespace primitives;

    // KD-tree in flat arrays. Inner nodes are stored depth-first (child A right after its parent), children and leaves
    // are referenced by index. Built by KDTreeBalancer::build(), kept in step with moving geometry by DynamicKDTree,
    // with deforming meshes by refit().
    struct KDTreeRoot
    {
        static constexpr KDTreeLink LeafFlag = KDTreeLink{1} << 31;

        // upper bound for depth(), sizes the traversal stacks
        static constexpr ASizeT MaxDepth = 64;

        AxisAlignedBoundingBox rootBounding;

        // inner node 0, or a leaf if the whole tree is a single leaf
        KDTreeLink rootLink;

        // per inner node, same index in both
        std::vector<KDTreeChildBoundings> childBoundings;
        std::vector<KDTreeChildLinks> childLinks;

        std::vector<KDTreeLeaf> leaves;

        // the geometry of all leaves back to back; geometry straddling a split occurs once per leaf
        PGeometryNodeList leafGeometry;

        // longest path from the root to a leaf, counted in nodes
        ASizeT treeDepth;

        // the same tree with up to KDTreeWideNode::Width children per node, built from the arrays above by
        // buildWideNodes(); wideRootLink is a leaf link if the whole tree is a single leaf
        KDTreeLink wideRootLink;
        std::vector<KDTreeWideNode> wideNodes;

        KDTreeRoot() noexcept;

        ~KDTreeRoot();

        [[nodiscard]] static bool isLeaf(KDTreeLink link) noexcept;

        // Flattens the pointer-based tree into the arrays, the wide nodes included; bounding is its root's box.
        void assign(const KDTreeNode& nodes, const AxisAlignedBoundingBox& bounding);

        // (Re)builds wideRootLink and wideNodes from rootLink and the inner node arrays.
        void buildWideNodes();

        // Fits the boxes to the geometry where it is now, whole in each of its leaves: the traversers test the boxes,
        // not the planes that split them, so the tree stays valid however its geometry moved or changed its form. It
        // stays as good as a new one as long as what shares a node stays together. Only for trees that hold each
        // geometry node in one leaf (ObjectSAHKDTreeBalancer): the others' boxes would grow from the parts in their
        // leaves to the whole.
        void refit();

        // The tree's SAH cost: the costs of its nodes by the surface areas of their boxes
        [[nodiscard]] Float cost(const KDTreeBuildParameters& parameters) const;

        // geometry of the leaf the link points to
        [[nodiscard]] GeometryNodeSpan geometryOf(KDTreeLink leafLink) const noexcept;

        [[nodiscard]] ASizeT depth() const noexcept;

        // inner nodes plus leaves
        [[nodiscard]] ASizeT nodeCount() const noexcept;
    };
}
