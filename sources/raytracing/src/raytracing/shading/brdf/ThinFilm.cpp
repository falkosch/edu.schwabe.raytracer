#include "raytracing/shading/brdf/ThinFilm.h"

namespace raytracer::brdf
{
    ThinFilm ThinFilm::of(
        const Float index, const Float thickness, const spectral::SpectralVector& wavelengths
    ) noexcept
    {
        return {index, spectral::SpectralVector(static_cast<Float>(4) * Pi<Float>() * thickness) / wavelengths};
    }
}
