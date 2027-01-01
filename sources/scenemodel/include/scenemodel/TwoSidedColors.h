#pragma once

#include "Color.h"

namespace scenemodel
{
    // The channels of a thin surface that reflects one colour and lets another through (two_sided_colors.h)
    struct TwoSidedColors
    {
        // All that it sends on, to either side: the sum of the two colours, kept within 1
        Color diffusion;
        // The share of that which leaves on the far side
        Color translucency;
        // With a measured spectrum among the two: what it lets through as a table over the diffusion's wavelengths,
        // kept within 1 (the raytracer takes the share from the two tables' means: ObjectShader::Material's
        // translucencyWhole); else empty
        std::shared_ptr<const SpectrumTable> transmitted;
        // The largest sum of the two before it was kept within 1: above 1 the surface would send on more than arrives
        Float most{};
    };
}
