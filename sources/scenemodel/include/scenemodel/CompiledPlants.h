#pragma once

#include "CompiledPlantKind.h"

#include <raytracing/geometry/forms/landscape/PlantPlace.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/SceneShader.h>
#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    // The plants on an object's landscape as the scene has them: the index of the object in the model, the kinds in the
    // model's order, where each plant stands, the share of its dead wood that moss covers and its object in the
    // raytracer's scene, the light that each one gives a fog (objectGlows; empty where they are to be found), and how
    // long it took to find the places
    struct CompiledPlants
    {
        vectorization::ASizeT landscape{};
        std::vector<CompiledPlantKind> kinds;
        std::vector<raytracer::PlantPlace> places;
        std::vector<vectorization::Float> moss;
        std::vector<raytracer::SceneObject*> standing;
        std::vector<raytracer::SceneShader::GlowList> glows;
        vectorization::Float_64 seconds{};
    };
}
