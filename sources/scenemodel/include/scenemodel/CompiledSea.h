#pragma once

#include <raytracing/shading/water/WaterFoam.h>
#include <raytracing/shading/water/WaterWaves.h>

#include <memory>

namespace scenemodel
{
    // The waves and the foam of some conditions, which all water under them shares: they go with the last of it
    struct CompiledSea
    {
        raytracer::WaveConditions conditions;
        std::weak_ptr<const raytracer::WaterWaves> waves;
        std::weak_ptr<const raytracer::WaterFoam> foam;
    };
}
