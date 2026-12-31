#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A storm that a tree or a landscape's trees went through. What it did to each of them follows from the tree
    // (tree_damage.h): it tears branches off, breaks the trunk or tears it out with its roots
    struct StormModel
    {
        // The wind at the treetops in m/s, its mean over some minutes; 0: there was none. 17 is a gale, 33 a hurricane
        Float speed{};
        // Where it came from, in degrees from -z (north) over +x (east): 270 from the west. In the space of the tree or
        // the landscape: it turns with them
        Float direction{static_cast<Float>(270)};
        // How long ago it was: what it felled has rotted since
        Float yearsAgo{};

        [[nodiscard]] bool operator==(const StormModel&) const = default;
    };
}
