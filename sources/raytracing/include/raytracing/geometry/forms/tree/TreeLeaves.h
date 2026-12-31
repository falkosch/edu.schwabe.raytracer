#pragma once

#include "BranchArrangement.h"
#include "LeafShape.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The leaves on the last level of a tree's branches, on the trunk where it has none
    struct TreeLeaves
    {
        LeafShape shape{LeafShape::Oval};
        // How many grow on one branch at most, as TreeBranches::count; 0: bare
        UInt_32 count{25};
        // The share of them that is there: the others have fallen, which moves none of those that stay
        Float share{One<Float>()};
        BranchArrangement arrangement{BranchArrangement::Around};
        // The share of the branch without leaves, from its base
        Float bare{};
        // Their length, and their width as a share of it
        Float size{static_cast<Float>(0.1)};
        Float sizeVariation{static_cast<Float>(0.2)};
        Float width{static_cast<Float>(0.6)};
        // As the branches', in degrees
        Float angle{static_cast<Float>(50)};
        Float angleVariation{static_cast<Float>(15)};
        // As the branches': -1 hangs straight down
        Float bend{};
        // How far they turn their upper sides to the sky: 0 as they grow around the branch, 1 all of them
        Float facing{Half<Float>()};

        [[nodiscard]] bool operator==(const TreeLeaves&) const = default;
    };
}
