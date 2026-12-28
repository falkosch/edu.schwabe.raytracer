#pragma once

#include "raytracing/shading/spectral/spectrum.h"

namespace raytracer
{
    using namespace vectorization;

    // What the photons bring to a point of a surface (CausticMap)
    struct CausticLight
    {
        spectral::Spectrum irradiance{spectral::Spectrum::zero()};

        // the mean cosine of the light's directions to the normal; 0 where no photon landed near
        Float cosine{};
    };
}
