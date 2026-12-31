#pragma once

#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What the air between a ray's origin and a place on its way does to the light from there, with the clouds in it:
    // what it adds to it, the share of it that passes per wavelength, and that share alike for all wavelengths (the
    // yellow-green's), for what must not differ between the pixels' wavelengths
    struct AirVeil
    {
        spectral::Spectrum light{spectral::Spectrum::zero()};
        spectral::SpectralVector transmittance{One<spectral::SpectralVector>()};
        Float passed{One<Float>()};
    };
}
