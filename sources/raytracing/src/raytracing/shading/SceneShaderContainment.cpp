#include "raytracing/shading/SceneShaderContainment.h"
#include "../../stdafx.h"

namespace raytracer
{
    SceneShaderContainment::SceneShaderContainment(
        PerLightShadowCache::ShadowCacheType& shadowCacheIn, StatisticsCookie& statisticsIn
    ) noexcept
        : incidentRay(), fresnel(), roughness(), visibilityCutoff(), sphereLightSamples(16), glossyRays(),
          pointLightSamples(), diffuseRays(),
          shadowCache(&shadowCacheIn), statistics(&statisticsIn)
    {
    }
}
