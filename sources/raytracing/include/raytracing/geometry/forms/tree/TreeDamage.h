#pragma once

#include "TreeFall.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What shade, drought, age and storms made of a grown tree (damageTree)
    struct TreeDamage
    {
        // Which of its parts go first
        UInt_32 seed{1};
        // How far it has rotted since it died, by the share of its wood's density that is lost: 0 alive, 1 a low stump.
        // The leaves go first (up to 0.1), then the twigs (0.3), the branches break to stubs (0.5) that fall off (0.7),
        // while the trunk of one that stands breaks (from 0.5 on) down to a stump (0.7)
        Float decay{};
        // Up to where along the trunk its branches died in the shade of its own crown and of the trees around it, as a
        // share of its length: they have no leaves, and the lower they are the less is left of them
        Float shaded{};
        // The share of its living crown that dried out from the top, by its branches' leaves: the lowest of those
        // branches hold withered leaves, the higher ones have lost them and their twigs
        Float dried{};
        // The share of the trunk's branches that a storm broke off
        Float tornBranches{};
        TreeFall fall{TreeFall::Standing};
        // Snapped: where the trunk broke, as a share of its length
        Float breakHeight{static_cast<Float>(0.3)};
        // One that fell: the way it did, in degrees from +x towards +z, and how steeply the ground rises that way
        Float direction{};
        Float groundSlope{};
        // Uprooted: how far the plate of roots and earth reaches around the trunk, and how deep
        Float rootRadius{One<Float>()};
        Float rootDepth{static_cast<Float>(0.4)};
        // How many bracket fungi can grow on a metre of its trunk: they come as it rots, none on one that lives
        Float fungi{};

        [[nodiscard]] bool operator==(const TreeDamage&) const = default;

        // Whether it leaves the tree as it grew
        [[nodiscard]] bool isNone() const noexcept
        {
            return !(decay > Zero<Float>()) && !(shaded > Zero<Float>()) && !(dried > Zero<Float>())
                && !(tornBranches > Zero<Float>()) && fall == TreeFall::Standing;
        }
    };
}
