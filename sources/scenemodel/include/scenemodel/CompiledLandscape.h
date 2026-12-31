#pragma once

#include <raytracing/geometry/forms/landscape/Landscape.h>
#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

namespace scenemodel
{
    // An object's landscape as the scene has it: the index of the object in the model, what it was generated from (its
    // clearings around other objects where they stood then) and the landscape, which the object borrows
    struct CompiledLandscape
    {
        vectorization::ASizeT object{};
        raytracer::LandscapeParameters parameters;
        raytracer::Landscape landscape;
    };
}
