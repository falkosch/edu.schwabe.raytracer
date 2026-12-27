#pragma once

#include "../spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What a primary ray of a denoised frame leaves of the light that the fog on its way scatters (Raytrace::fog),
    // apart from what it returns: the frame filters that light on its own (FogImage)
    struct PrimaryFog
    {
        // where the ray's samples lie within their strata, [0, 1): a dither over the pixels, so that neighbours take
        // other places of their rays (scatterInFog)
        Float shift;

        // the same for which of the faint lights the ray takes in a fog of many
        Float pickShift;

        spectral::Spectrum light;

        // about how much light that is, without noise (FogScattering::expected)
        Float expected;

        // how far along the ray the fog goes that the light comes from: to what the ray hits, or to the fog's end
        // before that; 0 without fog
        Float depth;

        PrimaryFog() noexcept;
    };
}
