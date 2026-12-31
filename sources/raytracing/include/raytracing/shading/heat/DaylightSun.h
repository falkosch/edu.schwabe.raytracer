#pragma once

#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A sun of a sky at one time of the day (Daylight), at a context's wavelengths
    struct DaylightSun
    {
        // The unit direction towards it and its irradiance on a surface facing it (0 below the horizon)
        Float4 direction{Zero<Float4>()};
        spectral::Spectrum irradiance{spectral::Spectrum::zero()};
        // How much of it passes the clouds on average
        Float passed{One<Float>()};
    };
}
