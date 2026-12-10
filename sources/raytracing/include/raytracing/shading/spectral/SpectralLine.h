#pragma once

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    // A spectral line: its wavelength (nm) and its power, relative to the other lines of a spectrum
    struct SpectralLine
    {
        Float wavelength;
        Float power;
    };
}
