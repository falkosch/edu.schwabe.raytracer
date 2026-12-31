#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where a tree that fell tore its roots out of a landscape's ground, in the landscape's own space: a pit of the
    // shape of half an ellipsoid, as wide across the tree's fall as the plate of its roots was and narrower along it,
    // since the plate turned about a line within it (Norman et al. 1995). What has crumbled off the plate since lies
    // half in the pit again and half as a mound where the plate stands
    struct GroundPit
    {
        // Where the trunk stood, x and z
        Float2 foot;
        // How far the plate reached around the trunk, and how deep
        Float radius{};
        Float depth{};
        // The way the tree fell, in degrees from +x towards +z
        Float direction{};
        // The share of the plate's earth that has crumbled off it, 0 to 1
        Float crumbled{};
        // How much of the pit still shows its earth, 0 to 1: litter and plants cover it from its rim down
        Float bare{};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const GroundPit& other) const noexcept;
    };
}
