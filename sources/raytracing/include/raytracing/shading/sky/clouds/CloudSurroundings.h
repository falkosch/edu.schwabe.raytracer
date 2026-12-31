#pragma once

#include "../HosekWilkieSky.h"
#include "../air_depth.h"
#include "CloudLight.h"

#include <vectorization.h>

#include <array>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // What clouds are lit by, and the air that they stand in, per band of the sky's model
    struct CloudSurroundings
    {
        // The brightest first
        std::vector<CloudLight> lights;
        // The radiance of the clear sky on average, and of the ground
        HosekWilkieSky::BandBlocks sky;
        HosekWilkieSky::BandBlocks ground;
        std::array<AirDepth, 2> air;
    };
}
