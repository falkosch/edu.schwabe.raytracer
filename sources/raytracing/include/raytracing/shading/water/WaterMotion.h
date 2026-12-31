#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where the waves have carried a piece of water, and how the surface lies there (WaterWaves::motionOf)
    struct WaterMotion
    {
        // How far it is from its place in still water (the scene's units), up in y
        Float4 shift;
        // The surface's slope there along x and z (rise over run, in these components)
        Float4 slopes;
        // The area that it covers per that in still water: less on the crests, where the water crowds, and below 0
        // where a crest has run over itself
        Float area;
    };
}
