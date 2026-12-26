#pragma once

#include "FogScattering.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct FogCache;
    struct Raytrace;
    class SceneShader;
    struct StatisticsCookie;

    // What the scene's fog (SceneShader::getFog, which there must be) does to the light along the ray up to the
    // distance: single scattering, the light of the scene's lights that the fog sends towards the ray's origin, with
    // their shadows, and the ambient light in place of the light that it scatters more than once.
    //
    // The light comes from up to so many samples (fewer the less the ray adds to the pixel), each a point of the ray
    // and a light with one shadow ray, picked together by about what they bring without shadows (FogRow), the point of
    // the light by what it brings (LightFluence). 0 samples (Whitted ray tracing) take 8 fixed points of the ray for
    // each light, without noise and without shadows. A diffuse ray, of which there are many, takes the ambient light
    // alone.
    [[nodiscard]] FogScattering scatterInFog(
        const SceneShader& scene, const Raytrace& raytrace, Float distance, ASizeT maxSamples, Float visibilityCutoff,
        FogCache& cache, StatisticsCookie& statistics
    ) noexcept;
}
