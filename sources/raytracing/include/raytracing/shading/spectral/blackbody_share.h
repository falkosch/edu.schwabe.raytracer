#pragma once

#include "WavelengthRange.h"

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    // The share of all that a blackbody of the temperature (kelvins) radiates that lies within the range
    [[nodiscard]] Float blackbodyShare(Float kelvin, const WavelengthRange& range) noexcept;
}
