#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where a ray goes through the surface of water with waves (WaveWalk), and how the surface lies there
    struct WaveCrossing
    {
        Float distance;
        // The slope along x and z (rise over run, in these components)
        Float4 slopes;
    };
}
