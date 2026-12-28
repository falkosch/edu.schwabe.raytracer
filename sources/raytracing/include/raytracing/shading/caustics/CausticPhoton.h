#pragma once

#include "raytracing/shading/spectral/spectrum.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A share of a light's flux that glass or mirrors sent on to a diffuse surface, where it landed (CausticMap)
    struct CausticPhoton
    {
        Float4 position;

        // the surface's geometric normal on the side it landed on, and the direction it came in (both unit)
        Float4 normal;
        Float4 direction;

        // Its flux per wavelength of its hero wavelength's context, per the light's emittance: whoever reads it takes
        // the light's spectrum at its own wavelengths, so that a lamp's lines stay where they are
        spectral::Spectrum flux;

        Float heroLambda;

        // the light's index in SceneShader::getLights()
        UInt_32 light;

        // the caster and light it was sent for (CausticPairs)
        UInt_32 pair;

        // how many of the wavelengths it carries, and whether a dispersive surface sent them another way than the
        // others: its flux is that of its wavelengths alone then, not of the 50 nm around them
        UInt_32 wavelengths;
        bool dispersed;
    };
}
