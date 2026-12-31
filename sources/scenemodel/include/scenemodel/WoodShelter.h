#pragma once

#include <vectorization.h>

#include <span>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // By how much more the wind turns a tree near the edge of a wood than one deep within it, whose wind the others
    // take: 1 there, about 2.5 at an edge before open land (ForestGALES' single-tree method, edge_gap_factor of the
    // package fgr). All in heights of the tree: how far the trees stand apart, how far it is upwind to the edge and how
    // wide the gap beyond that is (from 10 on, open land)
    [[nodiscard]] Float edgeGapFactor(Float spacing, Float toEdge, Float gap) noexcept;

    // How a wood shelters its trees from a storm, which changes as they fall: a tree at the wood's edge or behind a gap
    // gets more wind than one deep within, so that a storm fells swathes from there on
    class WoodShelter
    {
    public:
        // One of the wood's plants: where it stands (x, z) and how high it is, 0 for what gives no shelter
        struct Tree
        {
            Float2 foot;
            Float height{};
        };

        // from: where the wind comes from, in degrees from -z over +x (StormModel::direction). Beyond the landscape of
        // the sides along x and z around the y axis, what is seen up to its edge goes on: a wood without an edge there
        WoodShelter(std::span<const Tree> trees, const Float2& size, Float from);

        // The trees' indices, those first that the wind meets first
        [[nodiscard]] std::vector<ASizeT> upwindFirst() const;

        // The wind at the tree per that at the treetops of a wood without edges, 1 or more
        [[nodiscard]] Float windAt(ASizeT tree) const;

        // The tree fell or stands bare: it shelters no other
        void remove(ASizeT tree) noexcept;

    private:
        // 8 trees each, ordered by how far they stand across the wind: that, how far upwind they stand, their heights
        struct Block
        {
            Float8 across;
            Float8 upwind;
            Float8 heights;
        };

        // The blocks that reach into a strip across the wind
        [[nodiscard]] std::pair<ASizeT, ASizeT> blocksWithin(Float lowest, Float highest) const noexcept;

        std::vector<Block, AlignedAllocator<Block, YMM_ALIGNMENT>> blocks;
        // each block's last tree across the wind
        std::vector<Float> lasts;
        // where each tree is among the blocks' lanes, and which tree is there
        std::vector<ASizeT> places;
        std::vector<ASizeT> trees;
        // per tree: how far apart those around it stood before the storm
        std::vector<Float> spacings;
        // the way upwind and across it (x, z), and half the landscape's sides
        Float2 upwindWay;
        Float2 acrossWay;
        Float2 halfSize;
    };
}
