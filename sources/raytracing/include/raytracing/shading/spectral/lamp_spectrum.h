#pragma once

#include "CumulativeSpectrum.h"
#include "Lamp.h"

#include <memory>

namespace raytracer::spectral
{
    // The lamp's spectrum at a luminance of 1, built once for all lights of the lamp (the pointer owns nothing: the
    // spectra live as long as the program)
    [[nodiscard]] std::shared_ptr<const CumulativeSpectrum> lampSpectrum(Lamp lamp) noexcept;
}
