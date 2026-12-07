#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // 8 directions sampled from a lobe (Lobe::sample), one per SIMD lane
    struct [[nodiscard]] LobeSamples
    {
        // the unit directions the light comes from (a phase function's: the directions the walk goes on in)
        Float3x8 directions;

        // the lobe's value times the cosine to the normal per the density, without the lobe's colour and Fresnel
        // reflectance (which depend on the wavelength): what a ray in the direction is weighed by
        Float8 weights;

        // the directions' densities per solid angle (Lobe::density)
        Float8 densities;

        // the cosines the Fresnel reflectance takes: of the view direction to the microfacet normal that the direction
        // was reflected or refracted at, of the direction to the normal for a lobe without microfacets
        Float8 fresnelCosines;
    };
}
