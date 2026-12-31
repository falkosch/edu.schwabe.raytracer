#pragma once

#include "UnsampledFogLight.h"

#include <memory>
#include <vector>

namespace raytracer
{
    // A scene's lights and its glowing objects that are no lights, for the fog without samples: once per frame, given
    // to the spectral contexts (SceneShader::createSpectralContext)
    struct UnsampledFogLights
    {
        std::vector<UnsampledFogLight> lights;
        std::vector<UnsampledFogLight> glows;

        UnsampledFogLights(
            const std::vector<std::unique_ptr<LightInfo>>& sceneLights,
            const std::vector<std::shared_ptr<const LightInfo>>& sceneGlows
        );
    };
}
