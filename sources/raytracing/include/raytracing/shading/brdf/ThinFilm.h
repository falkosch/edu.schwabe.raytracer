#pragma once

#include <vectorization.h>

#include "raytracing/shading/spectral/wavelengths.h"

namespace raytracer::brdf
{
    using namespace vectorization;

    // A transparent film on a dielectric interface, so thin that the light its two sides reflect interferes: its
    // refraction index, and per wavelength of a context 4 pi times its thickness per the wavelength. Times the index and
    // the cosine inside the film that is the phase between the two sides' light
    struct ThinFilm
    {
        Float index{One<Float>()};
        spectral::SpectralVector phases{Zero<spectral::SpectralVector>()};

        // A film of the thickness in nanometres at the wavelengths (nm)
        [[nodiscard]] static ThinFilm
        of(Float index, Float thickness, const spectral::SpectralVector& wavelengths) noexcept;
    };
}
