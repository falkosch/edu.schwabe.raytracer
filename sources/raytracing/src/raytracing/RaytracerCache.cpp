#include "raytracing/RaytracerCache.h"
#include "../stdafx.h"

#include "raytracing/shading/SceneShader.h"

#include <algorithm>

namespace raytracer
{
    RaytracerCache::RaytracerCache(const RaytraceConfiguration& configurationIn)
        // a slot for each light and one for an environment light
        : configuration(configurationIn), statistics(),
          shadowCache(configurationIn.sceneShader->getLights().size() + One<ASizeT>()),
          irradianceCache(), recording()
    {
    }

    void RaytracerCache::resetShadowCache() noexcept
    {
        std::ranges::fill(shadowCache, PerLightShadowCache());
    }
}