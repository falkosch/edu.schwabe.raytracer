#include "raytracing/RaytracerCache.h"
#include "../stdafx.h"

#include "raytracing/shading/SceneShader.h"

#include <algorithm>

namespace raytracer
{
    RaytracerCache::RaytracerCache(const RaytraceConfiguration& configurationIn)
        // a slot for each light and one for an environment light
        : configuration(configurationIn), shadowCache(configurationIn.sceneShader->getLights().size() + One<ASizeT>()),
          // (the glowing objects after them)
          fog(configurationIn.sceneShader->getFog()
                  ? shadowCache.size() + configurationIn.sceneShader->getGlows().size()
                  : Zero<ASizeT>()),
          irradianceCache(), recording(), recordingContexts(), albedoContext(),
          dispersionThreshold(
              Two<Float>() * std::tan(configurationIn.perspectiveFOV * Pi<Float>() / static_cast<Float>(360))
              / static_cast<Float>(max(y(configurationIn.resolution), One<ASizeT>()))
          )
    {
    }

    void RaytracerCache::resetShadowCache() noexcept
    {
        std::ranges::fill(shadowCache, PerLightShadowCache());
        std::ranges::fill(fog.shadowCache, PerLightShadowCache());
    }
}