#pragma once

#include "DeviceLook.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The image of a sensor of one channel (greys, before any gain or palette, the resolution's pixels row by row) as
    // its device has it. The seed gives the noise: the same one for the same seed. seen may be image. w stays
    void deviceImage(
        const Float4* image, Float4* seen, const Size2& resolution, const DeviceLook& look, UInt_32 seed
    );
}
