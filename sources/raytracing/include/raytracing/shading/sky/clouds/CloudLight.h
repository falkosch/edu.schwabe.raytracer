#pragma once

#include "../HosekWilkieSky.h"

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // A sun or a moon as it lights clouds
    struct CloudLight
    {
        // Towards it from the ground, and the sine of its angular radius
        Float4 direction;
        Float sine;
        // Its light outside the air on a surface facing it, per band of the sky's model
        HosekWilkieSky::BandBlocks light;
    };
}
