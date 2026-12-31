#pragma once

namespace raytracer
{
    // How a trunk begins
    enum class StemBase
    {
        // It goes on straight down into the ground
        Ground,
        // It goes on the way it comes from: within the trunk that it forked from, or within the roots of a fallen one
        Within,
        // It broke off there
        Broken,
    };
}
