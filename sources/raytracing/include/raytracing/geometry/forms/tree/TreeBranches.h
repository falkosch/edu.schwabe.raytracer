#pragma once

#include "BranchArrangement.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // One level of a tree's branches: those that grow on the trunk, on these branches in turn, and so on. Angles are in
    // degrees, variations how far a value goes to either side of it at random
    struct TreeBranches
    {
        // How many grow on what carries them, at most: short ones carry fewer, down to a fifth
        UInt_32 count{30};
        // How many of them grow at one height, evenly around: a conifer's whorls
        UInt_32 perWhorl{1};
        BranchArrangement arrangement{BranchArrangement::Around};
        // The share of what carries them that is bare, from its base
        Float bare{};
        // Their length as a share of the length of what carries them; on the trunk by the crown's shape, else shorter
        // towards its tip
        Float length{static_cast<Float>(0.3)};
        Float lengthVariation{};
        // How far they grow away from the direction of what carries them, at its base (above the bare part) and at its
        // tip, evenly in between
        Float angle{static_cast<Float>(50)};
        Float tipAngle{static_cast<Float>(50)};
        // Of the angle and of the turn
        Float angleVariation{};
        // Around: how far each is turned against the one before (each whorl against the one below)
        Float turn{static_cast<Float>(137.5)};
        // How far they turn to the light (1: their tips point straight up) or hang by their weight (-1: straight down)
        Float bend{};
        // How far they wander off their way at random, from base to tip
        Float wobble{};

        [[nodiscard]] bool operator==(const TreeBranches&) const = default;
    };
}
