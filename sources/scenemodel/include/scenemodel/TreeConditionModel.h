#pragma once

#include "StormModel.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // What a tree went through since it grew: shade, drought, its death and a storm. The parts that it lost for it and
    // the moss on them are computed (tree_damage.h)
    struct TreeConditionModel
    {
        // Up to where along the trunk its branches died in the shade, as a share of its height: those of a dense wood
        // reach high up, a tree in a meadow has none
        Float shade{};
        // The share of the water its crown needs that it lacked for years, 0 to 1: it dries out from the top, where
        // water has the farthest to go. Of many it hits some harder than others, by as much on average
        Float drought{};
        // For how many years it has been dead; 0: it lives
        Float yearsDead{};
        // How many years a dead one of its kind takes until nothing but a low stump is left (above 0): about 20 for a
        // birch, 40 to 100 for a conifer
        Float yearsToRot{static_cast<Float>(40)};
        // How many years moss takes to cover its dead wood where that faces up; 0: none grows (too dry)
        Float mossYears{static_cast<Float>(40)};
        // How many bracket fungi grow on a metre of its dead trunk once it has rotted for a while; 0: none
        Float fungi{static_cast<Float>(3)};
        StormModel storm;
        // How well its roots hold in the ground: the turning moment in Nm that tears them out, per kg of its stem.
        // About 100 on wet or shallow ground, 200 on deep dry ground
        Float anchorage{static_cast<Float>(140)};
        // The bending strength of its green wood in MPa (modulus of rupture): 36 for a spruce, 46 for a pine, 63 for
        // a birch
        Float strength{static_cast<Float>(40)};

        [[nodiscard]] bool operator==(const TreeConditionModel&) const = default;
    };
}
