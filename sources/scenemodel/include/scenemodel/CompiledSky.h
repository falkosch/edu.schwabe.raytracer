#pragma once

#include <raytracing/shading/sky/CelestialBody.h>
#include <raytracing/shading/sky/SkyLight.h>

#include <vector>

namespace scenemodel
{
    // A sky's suns, moons and planets as the raytracer takes them (compileSky), before the sky's own brightness
    struct CompiledSky
    {
        // The suns that shine, then the moons and planets that do, as BackgroundModel has them (skyLightCount)
        std::vector<raytracer::sky::SkyLight> lights;
        // The nearest first
        std::vector<raytracer::sky::CelestialBody> bodies;
    };
}
