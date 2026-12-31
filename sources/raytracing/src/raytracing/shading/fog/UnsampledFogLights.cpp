#include "raytracing/shading/fog/UnsampledFogLights.h"
#include "../../../stdafx.h"

#include "raytracing/shading/LightInfo.h"

namespace raytracer
{
    UnsampledFogLights::UnsampledFogLights(
        const std::vector<std::unique_ptr<LightInfo>>& sceneLights,
        const std::vector<std::shared_ptr<const LightInfo>>& sceneGlows
    )
    {
        for (auto index = Zero<ASizeT>(); index < sceneLights.size(); ++index)
        {
            UnsampledFogLight::add(*sceneLights[index], index, lights);
        }
        for (auto index = Zero<ASizeT>(); index < sceneGlows.size(); ++index)
        {
            UnsampledFogLight::add(*sceneGlows[index], sceneLights.size() + One<ASizeT>() + index, glows);
        }
    }
}
