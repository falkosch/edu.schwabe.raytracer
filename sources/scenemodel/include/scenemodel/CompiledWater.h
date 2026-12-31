#pragma once

#include <raytracing/shading/water/WaveConditions.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The waves of an object's water as they are compiled (SceneCompiler::raiseWaves): what raises them, and where the
    // object stood then
    struct CompiledWater
    {
        raytracer::WaveConditions conditions;
        MFloat4x4 modelMatrix;
        // whether they stand out of its form (raytracer::WavyForm); else they are in its normals alone
        bool raised{};
    };
}
