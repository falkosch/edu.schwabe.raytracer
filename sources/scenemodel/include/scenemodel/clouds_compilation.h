#pragma once

#include "BackgroundModel.h"
#include "CloudsModel.h"

#include <raytracing/shading/sky/clouds/CloudLayerParameters.h>

namespace scenemodel
{
    using namespace vectorization;

    // What the raytracer generates the clouds from: in the scene's directions, where the wind has carried them since
    // midnight. Values that no clouds have are taken as the nearest that some do
    [[nodiscard]] raytracer::sky::CloudLayerParameters
    compileClouds(const CloudsModel& clouds, const BackgroundModel& background) noexcept;
}
