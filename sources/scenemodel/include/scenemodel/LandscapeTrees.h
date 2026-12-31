#pragma once

#include "FallingTree.h"

#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    // The trees of their own that stand on a landscape: those that a storm fells, in the model's order, and, where
    // anything falls on it, the feet of all with one trunk (x, z), which nothing falls through; in its own space
    struct LandscapeTrees
    {
        std::vector<FallingTree> falling;
        std::vector<Float2> trunks;

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const LandscapeTrees& other) const noexcept;
    };
}
