#pragma once

#include "TemperatureSpan.h"

#include <vectorization.h>

namespace raytracer
{
    class TemperatureScale;
}

namespace raytracer::color
{
    using namespace vectorization;

    // The span that shows most of a thermal image, as a camera's automatic level and span: from the apparent
    // temperature that a hundredth of its pixels stay below to the one that all but a hundredth do, at least LeastSpan
    // wide around their middle. By up to MostGainSamples pixels (automaticGain), evenly over the image
    [[nodiscard]] TemperatureSpan
    automaticSpan(const Float4* linearRGB, ASizeT count, const TemperatureScale& temperatures);

    constexpr auto LeastSpan = static_cast<Float>(2);
}
