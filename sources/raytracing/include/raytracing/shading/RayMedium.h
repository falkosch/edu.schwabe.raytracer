#pragma once

#include "spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct SurfaceShading;

    // What a ray inside a transmissive object is in: the object, its refraction indices against air and what it
    // absorbs, as the surface told where the ray entered it
    struct RayMedium
    {
        // the object, as RayCast::originIds has it; 0: none
        ASizeT id{};
        // the refraction index at the d line, and at each of the ray's wavelengths (the same where it doesn't
        // disperse)
        Float index{};
        bool dispersive{};
        spectral::SpectralVector indices;
        // the distances over which the light falls to 1 / e (beerLambertTransmittance)
        spectral::SpectralVector absorptionLengths;

        // Of the object's surface where the ray enters it. The surface's indices are relative to the medium around,
        // the one the ray comes from (surround), or to air (nullptr)
        [[nodiscard]] static RayMedium
        of(ASizeT id, const SurfaceShading& surface, const RayMedium* around) noexcept;

        // Brings the indices of a surface, which are relative to air, to those relative to this medium, which lies on
        // its outer side: glass in water refracts by the ratio of the two
        void surround(SurfaceShading& surface) const noexcept;
    };
}
