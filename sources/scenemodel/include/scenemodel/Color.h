#pragma once

#include "ColorSpace.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A colour as the user picked it: the space and the values there, kept as picked and converted where the scene is
    // compiled (color_conversion.h). The spectral spaces (Blackbody, D65, IlluminantA) have no luminance of their own:
    // they stand for luminance 1. A light takes only the colour's chromaticity, its brightness sets the amount.
    struct Color
    {
        ColorSpace space{ColorSpace::LinearSRGB};
        Float3 values{One<Float3>()};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const Color& other) const noexcept;

        [[nodiscard]] static Color linearSRGB(Float red, Float green, Float blue) noexcept;

        // The same value in every linear sRGB channel: a grey, or a scalar such as a roughness
        [[nodiscard]] static Color grey(Float value) noexcept;

        [[nodiscard]] static Color blackbody(Float kelvin) noexcept;

        // D65 or IlluminantA
        [[nodiscard]] static Color illuminant(ColorSpace space) noexcept;
    };
}
