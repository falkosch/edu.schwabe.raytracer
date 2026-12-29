#pragma once

#include "Palette.h"

#include <vectorization.h>

namespace raytracer::color
{
    using namespace vectorization;

    // The palette's colour for a display value from 0 to 1 (encoded for an sRGB display, as agx() gives them; clamped):
    // encoded alike, 1 in w. Linear between 9 colours that lie evenly over the values
    [[nodiscard]] Float4 paletteColor(Palette palette, Float value) noexcept;
}
