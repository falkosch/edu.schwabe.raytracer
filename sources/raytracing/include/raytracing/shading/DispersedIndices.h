#pragma once

#include "spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A dispersive interface's ratios of the indices per wavelength for a ray from the side it comes from: etaI /
    // etaT, then etaT / etaI
    struct DispersedIndices
    {
        spectral::SpectralVector itoT;
        spectral::SpectralVector ttoI;

        // Of the material's indices relative to the medium outside (SurfaceShading::refractionIndices), for a ray that
        // enters the material or leaves it
        [[nodiscard]] static DispersedIndices of(const spectral::SpectralVector& indices, bool leaving) noexcept;

        // The lanes (bits) whose light refracts at the cosine between the incident direction and the normal on its
        // side: those that don't reflect totally
        [[nodiscard]] UInt_32 refractingLanes(Float cosine) const noexcept;
    };
}
