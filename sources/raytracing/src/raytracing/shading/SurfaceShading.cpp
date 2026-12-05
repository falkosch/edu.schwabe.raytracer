#include "raytracing/shading/SurfaceShading.h"
#include "../../stdafx.h"

namespace raytracer
{
    SurfaceShading::SurfaceShading() noexcept
        : diffusion(), reflectance(), specular(), transmittance(), roughness(), refractionEta(), emittance()
    {
    }

    SurfaceShading::SurfaceShading(
        const spectral::Spectrum& diffusion, const spectral::Spectrum& reflectance,
        const spectral::Spectrum& specular, const Float4& roughness,
        const spectral::Spectrum& transmittance, const Float4& refractionEta,
        const spectral::Spectrum& emittance
    ) noexcept
        : diffusion(diffusion), reflectance(reflectance), specular(specular), transmittance(transmittance),
          roughness(roughness), refractionEta(refractionEta), emittance(emittance)
    {
    }
}
