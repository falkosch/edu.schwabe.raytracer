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
        Float3 values{1.f, 1.f, 1.f};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        bool operator==(const Color& other) const;

        static Color linearSRGB(Float red, Float green, Float blue);

        // The same value in every linear sRGB channel: a grey, or a scalar such as a roughness
        static Color grey(Float value);

        static Color blackbody(Float kelvin);

        // D65 or IlluminantA
        static Color illuminant(ColorSpace space);
    };
}
