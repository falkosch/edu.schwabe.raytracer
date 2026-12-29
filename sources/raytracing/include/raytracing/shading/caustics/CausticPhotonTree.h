#pragma once

#include "CausticLight.h"
#include "CausticPhoton.h"

#include "raytracing/shading/spectral/wavelengths.h"

#include <array>
#include <functional>
#include <span>
#include <vector>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    // Photons on surfaces and the light they bring to any point there: their density. Each photon spreads its flux over
    // the disc around it that holds a number of its neighbours (small where many land, at a caustic's focus, wide where
    // few do), so a point's light is the sum over the photons whose discs hold it. A tree eight wide over the discs'
    // boxes, its leaves blocks of eight photons, finds them.
    class CausticPhotonTree
    {
    public:
        using Photons = std::vector<CausticPhoton, AlignedAllocator<CausticPhoton>>;

        // Of nothing: no light anywhere
        CausticPhotonTree() noexcept = default;

        // Whether something of the scene lies on the way from the point in the direction within the reach: from any
        // thread
        using Probe = std::function<bool(const Float4& from, const Float4& direction, Float reach)>;

        // Whether nobody needs the tree any more: from any thread, and once true, it stays true
        using Cancelled = std::function<bool()>;

        [[nodiscard]] static bool never() noexcept
        {
            return false;
        }

        // Of one of every step photons, which stands for them. neighbours: how many of them a disc holds, a photon that
        // carries a part of the wavelengths counting as that part, and up to mostGrowth times as many where they lie
        // evenly. The least radius is the distance to the eye times leastAngle: what is smaller than a pixel would
        // show as specks. probe: finds the part of each disc that lies on the surface, which takes all of its light:
        // beside an edge or in a corner the rest would be lost. wavelengthStep: that of the contexts' range (nm).
        // cancelled: where it turns true, the build stops within milliseconds, and the tree is of no use.
        // Builds on all threads: not in a parallel region
        CausticPhotonTree(
            const Photons& photons, ASizeT step, Float neighbours, Float mostGrowth, const Float4& eye,
            Float leastAngle, const Probe& probe, Float wavelengthStep = spectral::DELTA_LAMBDA,
            const Cancelled& cancelled = never
        );

        // The light on the point of a surface with the unit normal at the context's wavelengths
        [[nodiscard]] CausticLight
        lightAt(const SpectralContext& context, const Float4& point, const Float4& normal) const noexcept;

    private:
        // eight boxes, a child's per lane
        struct Node
        {
            Float3x8 minimum;
            Float3x8 maximum;
        };

        // eight photons
        struct Block
        {
            Float3x8 positions;
            Float3x8 normals;
            // the photons' directions per the cosine at which they arrive, and that cosine
            Float3x8 directions;
            Float8 cosines;
            // 1 per the squared radius of the disc, and the flux per area at its middle: 2 / (pi r^2)
            Float8 reciprocals;
            Float8 densities;
            Float8 heroLambdas;
            // the share of the wavelengths it carries; 0 for a lane without a photon
            Float8 shares;
            Float8 dispersed;
            // the numbers of their lights
            Float8 lights;
            // the photons' fluxes at each of their wavelengths
            std::array<Float8, spectral::SPECTRAL_SAMPLES> fluxes;
        };

        // a photon, the squared radius of its disc, and the light per area at its middle per the photon's flux
        struct Disc
        {
            CausticPhoton photon;
            Float squaredRadius;
            Float density;
        };

        using Nodes = std::vector<Node, AlignedAllocator<Node>>;
        using Discs = std::vector<Disc, AlignedAllocator<Disc>>;

        std::vector<Block, AlignedAllocator<Block>> blocks;

        // The levels from the one over the blocks up to the root: node i's children are the nodes (or blocks) 8 i to
        // 8 i + 7 of the level below
        std::vector<Nodes> levels;

        [[nodiscard]] static UInt_32 lightOf(const Disc& disc) noexcept
        {
            return disc.photon.light;
        }

        // Into an order in which each node's photons lie side by side
        static void sortBySpace(std::span<Disc> discs, const Cancelled& cancelled);

        // The blocks of the discs, which it brings into the blocks' order
        void setBlocks(Discs& discs, const Cancelled& cancelled);

        // The discs' sizes, a block's the same
        void findDiscs(
            Discs& discs, Float neighbours, Float mostGrowth, const Float4& eye, Float leastAngle, const Probe& probe,
            const Cancelled& cancelled
        ) const;

        // One disc in place of up to eight of a light that lie close together for their size: their light stays, and a
        // point asks fewer of them
        static void merge(Discs& discs, Float wavelengthStep, const Cancelled& cancelled);

        // Up to eight discs side by side, as one, or their halves if they aren't close enough
        static void addMerged(std::span<const Disc> discs, Float wavelengthStep, Discs& merged);

        // The levels' boxes, from the photons' positions or, with their discs, from these
        void bound(bool discs);

        // The squared radius around the block's middle that holds the number of neighbours, or up to mostGrowth times
        // as many where they lie as densely. weights: the sums of the shares of all blocks before each, and of all.
        // reached: how far the block before had to look (squared; 0 for the first), and then how far this one had to
        [[nodiscard]] Float squaredRadiusAt(
            ASizeT block, Float neighbours, Float mostGrowth, const std::vector<Float>& weights, Float& reached
        ) const;

        // The part of the block's discs that lies on their surface, by a point of each: found on it by the probe, and
        // from the disc's middle in sight
        [[nodiscard]] Float shareOnSurface(ASizeT block, Float squaredRadius, const Probe& probe) const;

        // Calls visit(block) for each block whose box passes test(node), the mask of the children that do
        template <typename Test, typename Visit>
        void visitBlocks(const Test& test, const Visit& visit) const noexcept;
    };
}
