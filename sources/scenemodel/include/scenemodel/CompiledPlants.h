#pragma once

#include "CompiledPlantKind.h"

#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <raytracing/geometry/forms/landscape/PlantPlace.h>
#include <raytracing/scene/SceneObject.h>
#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    // The plants on an object's landscape as the scene has them: the index of the object in the model, what the landscape
    // was generated from as they took their places, the kinds in the model's order, where each plant stands and its
    // object in the raytracer's scene, and how long it took to find the places
    struct CompiledPlants
    {
        vectorization::ASizeT landscape{};
        raytracer::LandscapeParameters ground;
        std::vector<CompiledPlantKind> kinds;
        std::vector<raytracer::PlantPlace> places;
        std::vector<raytracer::SceneObject*> standing;
        vectorization::Float_64 seconds{};
    };
}
