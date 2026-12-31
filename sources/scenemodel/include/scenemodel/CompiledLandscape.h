#pragma once

#include "FelledTree.h"
#include "LandscapeTrees.h"

#include <raytracing/geometry/forms/landscape/Landscape.h>
#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    // An object's landscape as the scene has it: the index of the object in the model, what it was generated from (its
    // clearings around other objects where they stood then), without the pits that fallen trees left, and the landscape
    // with them (dug), which the object borrows; the trees of their own on it, how those fell that a storm did, and
    // whether that and its plants are up to date
    struct CompiledLandscape
    {
        vectorization::ASizeT object{};
        raytracer::LandscapeParameters parameters;
        raytracer::Landscape landscape;
        bool dug{};
        LandscapeTrees trees;
        std::vector<FelledTree> felled;
        bool settled{};
    };
}
