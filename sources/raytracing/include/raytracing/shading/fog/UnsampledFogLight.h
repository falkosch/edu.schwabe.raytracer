#pragma once

#include "FogLight.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A light as the fog without samples takes it (scatterInFog): the fog light alone tells what it brings, without a
    // look at the light itself. So its bounds have to be those of the light, not only hold them, and its power has to
    // be right. Made once per frame, from up to 100 points around each light; the same for all spectral contexts.
    struct UnsampledFogLight
    {
        // the power per the light's emittance, a mirrored spot's beam as a cone
        FogLight light;

        // How much of that power the light really sends, on the mean over its bounds and per colour channel: less for
        // a beam that barn doors, a honeycomb or a gobo cut, coloured by a gobo or an image; 1 for the kinds whose
        // power is right without it
        Float4 share;

        // Adds the light with the index to the list as FogLight::add does, but for what sends nothing
        static void add(const LightInfo& light, ASizeT index, std::vector<UnsampledFogLight>& lights);
    };
}
