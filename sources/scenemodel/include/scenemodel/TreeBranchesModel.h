#pragma once

#include <raytracing/geometry/forms/tree/BranchArrangement.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // One level of a tree's branches (raytracer::TreeBranches): those on the trunk, on these in turn, and so on. Angles
    // are in degrees; a variation tells how far a value goes to either side of it at random
    struct TreeBranchesModel
    {
        // How many grow on what carries them, at most: short ones carry fewer
        int count{30};
        // How many of them grow at one height, evenly around: a conifer's whorls
        int perWhorl{1};
        // On all sides, each turned against the one before, or to the left and right by turns
        raytracer::BranchArrangement arrangement{raytracer::BranchArrangement::Around};
        // The share of what carries them that is bare, from its base, 0 to 1
        Float bare{};
        // Their length as a share of the length of what carries them
        Float length{static_cast<Float>(0.3)};
        Float lengthVariation{};
        // The angle between them and what carries them, at its base and at its tip
        Float angle{static_cast<Float>(50)};
        Float tipAngle{static_cast<Float>(50)};
        // Of the angles and of the turn
        Float angleVariation{};
        // Around: how far each is turned against the one before (each whorl against the one below)
        Float turn{static_cast<Float>(137.5)};
        // Up to the light (1: their tips point straight up) or down by their weight (-1)
        Float bend{};
        // How far they wander off their way at random, from base to tip
        Float wobble{};

        [[nodiscard]] bool operator==(const TreeBranchesModel&) const = default;
    };
}
