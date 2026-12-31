#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // What clouds hide from a thermal camera's ray
    struct CloudCover
    {
        // How much of what lies behind them, which they shine in place of as black bodies: their emissivity
        Float share{};
        // How high above the ground (m) what shines lies on average
        Float height{};
    };
}
