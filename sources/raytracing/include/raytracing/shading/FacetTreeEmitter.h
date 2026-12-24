#pragma once

#include "FacetEmitter.h"

#include "../geometry/forms/Form.h"

#include <vectorization.h>

#include <optional>
#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A form of many facets as the shape of a light (FormLightGeometry): a mesh of more than FacetEmitter::MaxFacets
    // facets, or a CSG form whose surface takes more. Weighing every facet at every hit is too much for them, so the
    // facets lie in a tree, 8 children per node, each with its facets' box, their area and the cone
    // of their normals (Conty Estevez and Kulla 2018, "Importance Sampling of Many Lights with Adaptive Tree
    // Splitting"): a shadow ray's facet is picked child by child by what the children may bring to the point (their
    // area by the cosines that the cone and the point's normal allow at best, per the squared distance; none where a
    // child's facets all face away or lie below the point's horizon), then among the up to 8 facets of a leaf. Its point
    // is spread evenly over the facet, or over the solid angle of one that is near for its size (Arvo 1995,
    // "Stratified Sampling of Spherical Triangles"). The light is the samples' mean (a plain Monte Carlo estimate:
    // there is no exact irradiance to take the lit share of, as the few facets of a FacetEmitter have it).
    struct FacetTreeEmitter
    {
        static constexpr ASizeT Width = Float8::SIZE;

        // a link to a leaf: the index of its block with this bit; no child in a lane
        static constexpr UInt_32 LeafFlag = 0x80000000u;
        static constexpr UInt_32 NoChild = 0xffffffffu;

        // the most nodes from the root down to a leaf
        static constexpr ASizeT MaxDepth = 64;

        // A node's children in lanes: their facets' boxes (relative to the light's position: centers and half sizes), the cones of
        // their facets' normals (the axis, the half angle's cosine and sine; a cosine of -1 for all directions), their
        // facets' area (0 for a lane without a child), and the links to them (a node's index, or a leaf's block)
        struct Node
        {
            Float3x8 centers;
            Float3x8 halfSizes;
            Float3x8 axes;
            Float8 cosines;
            Float8 sines;
            Float8 areas;
            // their facets' areas as seen along the axes (x, y, z) and against them: the sums of each facet's area
            // times its normal's positive and negative components
            Float3x8 areasAlong;
            Float3x8 areasAgainst;
            UInt_32 links[Width];
        };

        // A point that sees the facets (relative to the light's position), its normal, and the cut through the tree
        // that its samples start from, the same for all of them: the root's children, and in place of those that are
        // near for their size (MaxSplits of them at most, the ones that may bring the most first) their children
        // (the adaptive splitting of Conty Estevez and Kulla, as a cut: what a node's facets may bring is a rough
        // bound while the point is in or near their box, and its children's bounds tell more), each with what it may
        // bring
        struct View
        {
            // the most nodes replaced by their children, and the cut's blocks of 8 entries
            static constexpr ASizeT MaxSplits = 7;
            static constexpr ASizeT CutBlocks = MaxSplits + 1;

            // The children and leaves whose weights the view keeps, by their links (NoChild: none): a hit's samples go
            // down the same nodes, the upper ones all of them
            static constexpr UInt_32 WeighedLinks = 16;

            Float4 point;
            Float4 normal;
            // the cut's entries: their weights (0 for none and for a node that its children replaced), the links to
            // them, the blocks in use, each block's sum and the sum of all
            Float8 cutWeights[CutBlocks];
            UInt_32 cutLinks[CutBlocks * Width];
            ASizeT cutBlocks;
            Float cutSums[CutBlocks];
            Float cutWhole;
            mutable UInt_32 weighedLinks[WeighedLinks];
            mutable Float8 weights[WeighedLinks];
        };

        // Points of the facets relative to the point that sees them, and the solid angle per unit of the sample
        // variables there (1 / density), 0 for a sample without a point
        struct Samples
        {
            Float3x8 toPoints;
            Float8 solidAngles;
        };

        // nodes[0] is the root; the leaves' facets, 8 per block
        std::vector<Node> nodes;
        std::vector<FacetEmitter::Block> blocks;

        // A weight per facet, in the blocks' lanes, by which the samples pick it besides what it may bring (an
        // image's brightness on it: weigh_facets_by_image.h); empty for none. The nodes' areas are their facets'
        // times the weights then
        std::vector<Float8> placeWeights;

        // How far the form's surface is from the facets that stand for it, and its area per theirs (FacetEmitter's)
        Float depth{Zero<Float>()};
        Float areaScale{One<Float>()};

        // The form's, its points placed by the matrix: a mesh's facets or a finite CSG node's or layer's (of 48 steps
        // around a full turn), or none if it isn't one of these (or its facets don't stand for its surface)
        [[nodiscard]] static std::optional<FacetTreeEmitter> of(const Form& form, const MFloat4x4& model);

        // The tree over the facets
        [[nodiscard]] static FacetTreeEmitter of(const FacetEmitter& facets);

        [[nodiscard]] Float area() const noexcept;

        // The facets in the tree's order: how many places there are (some of them empty, of area 0), and the one at a
        // place
        [[nodiscard]] ASizeT facetPlaces() const noexcept;
        [[nodiscard]] FacetEmitter::Facet facetAt(ASizeT place) const noexcept;

        // Sets the weights, one per place, and the nodes' areas by them (none for an empty list: the plain areas)
        void weigh(std::span<const Float> perPlace);

        // What a point (relative to the light's position) of a surface of the normal sees of the facets
        [[nodiscard]] View viewFrom(const Float4& point, const Float4& normal) const noexcept;

        // An estimate of the light of all facets per radiance, without what they hide of each other: what the cut's
        // entries may bring at best, a bound but for the distances within their boxes
        [[nodiscard]] Float irradianceEstimate(const View& view) const noexcept;

        // The points for 8 values of three sample variables in [0, 1): one picks the facet, two the point of it; for
        // the first count of them, the others get none
        [[nodiscard]] Samples sample(
            const View& view, const Float8& xiPick, const Float8& xiX, const Float8& xiY, ASizeT count = Width
        ) const noexcept;

        // The density per solid angle with which sample gives the direction to the point of the surface, relative to
        // the view's
        [[nodiscard]] Float density(const View& view, const Float4& toPoint, Float tolerance) const noexcept;

    private:
        // What a node's children may bring to the view's point at best, per radiance
        [[nodiscard]] Float8 importance(const Node& node, const View& view) const noexcept;

        // The weights of what a link leads to, a node's children or a leaf's facets, which the view keeps
        [[nodiscard]] const Float8& weightsOf(UInt_32 link, const View& view) const noexcept;
    };
}
