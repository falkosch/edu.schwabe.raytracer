#pragma once

#include "TwoSidedColors.h"

namespace scenemodel
{
    // The raytracer's diffusion and translucency of a thin surface that reflects one colour and lets another through
    // (a leaf: what it reflects, R, and what it transmits, T, differ by the wavelength): the diffusion R + T and the
    // translucency T / (R + T), so that the near side gets R and the far side T of the light. Per linear sRGB channel
    // for two picked colours; with a measured spectrum among them per wavelength, as tables every nm over both
    // spectra's ranges (a picked colour as the reflectance it upsamples to, held beyond the visible as the tables are)
    [[nodiscard]] TwoSidedColors twoSidedColors(const Color& reflected, const Color& transmitted);
}
