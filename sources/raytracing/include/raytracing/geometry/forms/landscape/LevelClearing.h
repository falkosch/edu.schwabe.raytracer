#pragma once

#include <vectorization.h>

#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A place in a landscape whose ground is brought to one height, as a building site is levelled: within an outline
    // and its margin the height itself, around it blending into the ground as it is. In the landscape's own space
    struct LevelClearing
    {
        // The outline's corners (x, z), in either order around it, 3 or more; without any it levels nothing
        std::vector<Float2> outline;
        // How far the level ground reaches beyond the outline
        Float margin{};
        // Over how much more than that it blends into the ground around it (0: a cliff)
        Float blend{};
        // The height; none: the mean of the ground that it levels, as a site balances what it cuts and fills
        std::optional<Float> height{};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const LevelClearing& other) const noexcept;
    };
}
