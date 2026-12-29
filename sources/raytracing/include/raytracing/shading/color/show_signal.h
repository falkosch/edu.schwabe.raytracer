#pragma once

#include "Palette.h"

#include <vectorization.h>

#include <optional>

namespace raytracer::color
{
    using namespace vectorization;

    // A row of a render's linear colours, each times the scale (an exposure, a gain), as the display shows them
    // (encoded): through agx(), or with a palette, for a sensor of one channel, whose colours are greys, the grey's
    // value through agx()'s curve and then the palette's colour for it
    void showSignal(
        const Float4* linearRGB, Float4* displayed, ASizeT count, Float scale, std::optional<Palette> palette
    ) noexcept;
}
