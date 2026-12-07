#pragma once

#include "spectral/spectrum.h"

namespace raytracer
{
    using namespace vectorization;

    struct LightShading
    {
        spectral::Spectrum ambient;
        spectral::Spectrum diffuse;

        // the irradiance on the far side of a thin translucent surface (SurfaceShading::translucency)
        spectral::Spectrum translucent{spectral::Spectrum::zero()};
        spectral::Spectrum specular;
        spectral::Spectrum reflected;
        spectral::Spectrum transmitted;

        LightShading() noexcept;

        explicit LightShading(const spectral::Spectrum& ambient) noexcept;
    };
}
