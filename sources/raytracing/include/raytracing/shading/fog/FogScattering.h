#pragma once

#include "../spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What the fog along a ray does to its light: what it lets pass of the light from the ray's end, and what it adds
    // of the lights' light that it scatters towards the ray's origin
    struct FogScattering
    {
        Float transmittance;
        spectral::Spectrum light;
        // about that light, summed over the wavelengths: without shadows and wisps, by the lights' distances and the
        // fog's shape alone, so without noise, and at FogContext's reference wavelengths, so alike in every context
        Float expected;
        // how far along the ray the fog goes: to the ray's end, or to its own before that; 0 without fog
        Float depth;
        // where along the ray it has taken a half of what it takes (FogWay::middle); 0 without fog, and where no air of
        // a sky shows before it
        Float middle;
        // what the air before it adds in the place of what it takes of that air's light (Raytracer::fogAlong)
        spectral::Spectrum before;

        // No fog
        FogScattering() noexcept;
    };
}
