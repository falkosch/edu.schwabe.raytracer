#pragma once

#include "Palette.h"
#include "TemperatureSpan.h"

#include <vectorization.h>

namespace raytracer
{
    class TemperatureScale;
}

namespace raytracer::color
{
    using namespace vectorization;

    // A row of a thermal render's signals (greys) as the display shows them (encoded): the palette's colour for each
    // apparent temperature's place in the span, evenly, the ends' beyond it. No exposure and no tone curve: the colours
    // tell temperatures
    void showTemperatures(
        const Float4* linearRGB, Float4* displayed, ASizeT count, const TemperatureScale& temperatures,
        const TemperatureSpan& span, Palette palette
    ) noexcept;
}
