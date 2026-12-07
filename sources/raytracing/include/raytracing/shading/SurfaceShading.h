#pragma once

#include "spectral/spectrum.h"

namespace raytracer
{
    using namespace vectorization;

    struct SurfaceShading
    {
        spectral::Spectrum diffusion;

        spectral::Spectrum reflectance;

        spectral::Spectrum specular;

        spectral::Spectrum transmittance;

        Float4 roughness;

        Float4 refractionEta;

        spectral::Spectrum emittance;

        // Subsurface scattering: the mean free paths of the light inside (scene units, per wavelength), over which
        // the diffusion spreads the light that enters around a hit (brdf::BurleyProfile); 0 for none, Lambert's
        // diffusion at the hit
        spectral::Spectrum subsurface{spectral::Spectrum::zero()};

        SurfaceShading() noexcept;

        SurfaceShading(
            const spectral::Spectrum& diffusion, const spectral::Spectrum& reflectance,
            const spectral::Spectrum& specular, const Float4& roughness,
            const spectral::Spectrum& transmittance, const Float4& refractionEta,
            const spectral::Spectrum& emittance
        ) noexcept;
    };
}
