#pragma once

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // What brings an image of linear colours to the display's brightness, as a camera's automatic gain does: 1 per the
    // luminance that all but a hundredth of its pixels stay below, which the image shows as white then; 1 for an image
    // without light. By up to MostGainSamples pixels, evenly over the image
    [[nodiscard]] Float automaticGain(const Float4* linearRGB, ASizeT count);

    constexpr ASizeT MostGainSamples = 65536;
}
