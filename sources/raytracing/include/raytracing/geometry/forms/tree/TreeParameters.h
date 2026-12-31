#pragma once

#include "CrownShape.h"
#include "TreeBranches.h"
#include "TreeDamage.h"
#include "TreeLeaves.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // What a tree, a bush or a fern is generated from (growTree), by levels of branches as Weber and Penn 1995 describe
    // it: it stands on y = 0 around the y axis. Angles are in degrees
    struct TreeParameters
    {
        // The most facets of a tree, 2.9 GB: one that would have more grows fewer of its branches or leaves
        static constexpr ASizeT MaxFacets = ASizeT{1} << 24;

        // The most facets around and along a trunk
        static constexpr UInt_32 MaxDetail = 512;

        UInt_32 seed{1};
        // The trunk's length, and its radius at the ground without the flare
        Float height{static_cast<Float>(8)};
        Float trunkRadius{static_cast<Float>(0.15)};
        // How much wider it is right at the ground, as a share of the radius
        Float flare{static_cast<Float>(0.5)};
        // How many trunks rise from the ground, each its own way: a bush, a fern's fronds; and how much shorter than
        // the first one the others may be, as a share of it
        UInt_32 stems{1};
        Float stemVariation{static_cast<Float>(0.3)};
        // How far they lean from upright
        Float lean{};
        Float leanVariation{};
        // How often each trunk divides in two, from where its crown begins to the middle of that, and the angle between
        // the two
        UInt_32 forks{};
        Float forkAngle{static_cast<Float>(40)};
        // As the branches' (TreeBranches)
        Float bend{};
        Float wobble{static_cast<Float>(10)};
        CrownShape crown{CrownShape::Sphere};
        // How much thinner a shorter branch is: the exponent of its length's share of the length of what carries it
        Float thinning{static_cast<Float>(1.2)};
        // From the trunk's branches to the twigs
        std::vector<TreeBranches> levels;
        TreeLeaves leaves;
        // The facets around the trunk and along it, up to MaxDetail, half as many on each level after it, and no fewer
        // than 3 and 2
        UInt_32 detail{16};
        // What came over it once it had grown
        TreeDamage damage;

        [[nodiscard]] bool operator==(const TreeParameters&) const = default;
    };
}
