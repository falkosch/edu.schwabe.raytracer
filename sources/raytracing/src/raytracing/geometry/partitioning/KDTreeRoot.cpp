#include "raytracing/geometry/partitioning/KDTreeRoot.h"
#include "../../../stdafx.h"

#include "raytracing/geometry/partitioning/KDTreeNodeChildren.h"

#include <array>
#include <cassert>
#include <limits>

namespace raytracer
{
    namespace
    {
        // from how much geometry on the leaves' boxes and costs are worth several threads
        constexpr ASizeT ParallelSize = 4096;

        // Copies the pointer-based tree into the flat arrays of the root, depth-first, so that child A follows its
        // parent directly. Returns the link to the copied node.
        [[nodiscard]] KDTreeLink flatten(const KDTreeNode& node, KDTreeRoot& root)
        {
            if (!node.children)
            {
                const auto offset = root.leafGeometry.size();
                const auto count = node.geometryNodes ? node.geometryNodes->size() : ASizeT{0};
                if (count > 0)
                {
                    root.leafGeometry.insert(
                        root.leafGeometry.end(), node.geometryNodes->cbegin(), node.geometryNodes->cend()
                    );
                }
                assert(root.leafGeometry.size() <= std::numeric_limits<std::uint32_t>::max());
                root.leaves.push_back(
                    KDTreeLeaf{static_cast<std::uint32_t>(offset), static_cast<std::uint32_t>(count)}
                );
                assert(root.leaves.size() <= KDTreeRoot::LeafFlag);
                return static_cast<KDTreeLink>(root.leaves.size() - 1) | KDTreeRoot::LeafFlag;
            }

            const auto inner = root.childLinks.size();
            assert(inner < KDTreeRoot::LeafFlag);
            root.childBoundings.push_back(KDTreeChildBoundings{node.children->boundingA, node.children->boundingB});
            root.childLinks.emplace_back();
            const auto childA = flatten(node.children->childA, root);
            const auto childB = flatten(node.children->childB, root);
            root.childLinks[inner] = KDTreeChildLinks{childA, childB};
            return static_cast<KDTreeLink>(inner);
        }

        using WideBoxes = std::array<AxisAlignedBoundingBox, KDTreeWideNode::Width>;
        using WideLinks = std::array<KDTreeLink, KDTreeWideNode::Width>;

        // Appends the lanes for child: the child itself if it is a leaf or levels is 0, otherwise the lanes of its
        // children one level further down, child A's first (depth-first, like the binary traversal).
        void addLanes(
            const KDTreeRoot& root, const AxisAlignedBoundingBox& box, const KDTreeLink child, const ASizeT levels,
            WideBoxes& boxes, WideLinks& links, ASizeT& count
        ) noexcept
        {
            if (levels == Zero<ASizeT>() || KDTreeRoot::isLeaf(child))
            {
                boxes[count] = box;
                links[count++] = child;
                return;
            }
            const auto& childBoxes = root.childBoundings[child];
            const auto& grandchildren = root.childLinks[child];
            addLanes(root, childBoxes.boundingA, grandchildren.childA, levels - One<ASizeT>(), boxes, links, count);
            addLanes(root, childBoxes.boundingB, grandchildren.childB, levels - One<ASizeT>(), boxes, links, count);
        }

        // Builds the wide node for a binary inner node from its descendants KDTreeWideNode::Levels levels down,
        // depth-first. Returns its index.
        [[nodiscard]] KDTreeLink collapse(const KDTreeLink inner, KDTreeRoot& root)
        {
            WideBoxes boxes;
            WideLinks links{};
            auto count = Zero<ASizeT>();
            addLanes(root, root.childBoundings[inner].boundingA, root.childLinks[inner].childA,
                     KDTreeWideNode::Levels - One<ASizeT>(), boxes, links, count);
            addLanes(root, root.childBoundings[inner].boundingB, root.childLinks[inner].childB,
                     KDTreeWideNode::Levels - One<ASizeT>(), boxes, links, count);

            const auto index = root.wideNodes.size();
            assert(index < KDTreeRoot::LeafFlag);
            root.wideNodes.emplace_back();
            for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
            {
                if (!KDTreeRoot::isLeaf(links[lane]))
                {
                    links[lane] = collapse(links[lane], root);
                }
            }

            // root.wideNodes may have grown in the meantime
            auto& node = root.wideNodes[index];
            node.planes.fill(Zero<KDTreeWideLanes>());
            for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
            {
                node.planes[0][lane] = x(boxes[lane].minimum);
                node.planes[1][lane] = x(boxes[lane].maximum);
                node.planes[2][lane] = y(boxes[lane].minimum);
                node.planes[3][lane] = y(boxes[lane].maximum);
                node.planes[4][lane] = z(boxes[lane].minimum);
                node.planes[5][lane] = z(boxes[lane].maximum);
            }
            node.links = links;
            node.lanes = (One<std::uint32_t>() << count) - One<std::uint32_t>();
            return static_cast<KDTreeLink>(index);
        }
    }

    KDTreeRoot::KDTreeRoot() noexcept
        : rootBounding(), rootLink(LeafFlag), childBoundings(), childLinks(), leaves(), leafGeometry(), treeDepth(),
          wideRootLink(LeafFlag), wideNodes()
    {
    }

    KDTreeRoot::~KDTreeRoot() = default;

    bool KDTreeRoot::isLeaf(const KDTreeLink link) noexcept
    {
        return (link & LeafFlag) != 0;
    }

    void KDTreeRoot::assign(const KDTreeNode& nodes, const AxisAlignedBoundingBox& bounding)
    {
        rootBounding = bounding;
        treeDepth = nodes.depth();
        assert(treeDepth <= MaxDepth);

        childBoundings.clear();
        childLinks.clear();
        leaves.clear();
        leafGeometry.clear();
        const auto nodesCount = nodes.nodeCount();
        childBoundings.reserve(nodesCount / 2);
        childLinks.reserve(nodesCount / 2);
        leaves.reserve(nodesCount / 2 + 1);
        rootLink = flatten(nodes, *this);
        buildWideNodes();
    }

    void KDTreeRoot::buildWideNodes()
    {
        wideNodes.clear();
        wideNodes.reserve(childLinks.size() / KDTreeWideNode::Levels + One<ASizeT>());
        wideRootLink = isLeaf(rootLink) ? rootLink : collapse(rootLink, *this);
        // the reserve above is an estimate
        wideNodes.shrink_to_fit();
    }

    void KDTreeRoot::refit()
    {
        const auto leafCount = static_cast<int>(leaves.size());
        std::vector<AxisAlignedBoundingBox> leafBoundings(leaves.size());

#pragma omp parallel for if (leafGeometry.size() >= ParallelSize)
        for (int i = Zero<int>(); i < leafCount; ++i)
        {
            auto bounding = AxisAlignedBoundingBox();
            for (const auto* node : geometryOf(static_cast<KDTreeLink>(i) | LeafFlag))
            {
                bounding = node->includeInBounding(bounding);
            }
            leafBoundings[static_cast<ASizeT>(i)] = bounding;
        }

        // the children come after their parent
        const auto boundingOf = [&](const KDTreeLink link)
        {
            return isLeaf(link) ? leafBoundings[link & ~LeafFlag]
                                : extendBy(childBoundings[link].boundingA, childBoundings[link].boundingB);
        };
        for (auto inner = childLinks.size(); inner-- > Zero<ASizeT>();)
        {
            const auto& links = childLinks[inner];
            childBoundings[inner] = KDTreeChildBoundings{boundingOf(links.childA), boundingOf(links.childB)};
        }
        rootBounding = boundingOf(rootLink);
        buildWideNodes();
    }

    Float KDTreeRoot::cost(const KDTreeBuildParameters& parameters) const
    {
        const auto leafCount = static_cast<int>(leaves.size());
        std::vector<Float> leafCosts(leaves.size());

#pragma omp parallel for if (leafGeometry.size() >= ParallelSize)
        for (int i = Zero<int>(); i < leafCount; ++i)
        {
            auto costs = One<Float>();
            for (const auto* node : geometryOf(static_cast<KDTreeLink>(i) | LeafFlag))
            {
                costs += node->getIndividualIntersectionCosts();
            }
            leafCosts[static_cast<ASizeT>(i)] = y(parameters.costParameters) * costs;
        }

        // in the nodes' order: sums per thread would change with their number
        const auto costOf = [&](const KDTreeLink link, const AxisAlignedBoundingBox& bounding)
        {
            return surfaceArea(bounding) * (isLeaf(link) ? leafCosts[link & ~LeafFlag] : x(parameters.costParameters));
        };
        auto sum = costOf(rootLink, rootBounding);
        for (auto inner = Zero<ASizeT>(); inner < childLinks.size(); ++inner)
        {
            sum += costOf(childLinks[inner].childA, childBoundings[inner].boundingA)
                + costOf(childLinks[inner].childB, childBoundings[inner].boundingB);
        }
        return sum;
    }

    GeometryNodeSpan KDTreeRoot::geometryOf(const KDTreeLink leafLink) const noexcept
    {
        assert(isLeaf(leafLink));
        const auto& leaf = leaves[leafLink & ~LeafFlag];
        return GeometryNodeSpan(leafGeometry.data() + leaf.offset, leaf.count);
    }

    ASizeT KDTreeRoot::depth() const noexcept
    {
        return treeDepth;
    }

    ASizeT KDTreeRoot::nodeCount() const noexcept
    {
        return childLinks.size() + leaves.size();
    }
}
