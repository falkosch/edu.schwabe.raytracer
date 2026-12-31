#pragma once

#include "FelledTree.h"
#include "FormOperandModel.h"
#include "LandscapeTrees.h"

#include <raytracing/geometry/forms/csg/CutMesh.h>
#include <raytracing/geometry/forms/landscape/Landscape.h>
#include <raytracing/geometry/forms/landscape/LandscapeParameters.h>
#include <vectorization.h>

#include <memory>
#include <vector>

namespace scenemodel
{
    // An object's landscape as the scene has it: the index of the object in the model, what it was generated from (its
    // clearings around other objects where they stood then), without the pits that fallen trees left, and the landscape
    // with them (dug); the solids that are cut out of it (those around other objects as well) and it without them, null
    // where nothing is cut or where they don't compile: the object borrows that, else the landscape's mesh; the trees
    // of their own on it, how those fell that a storm did, and whether that and its plants are up to date
    struct CompiledLandscape
    {
        vectorization::ASizeT object{};
        raytracer::LandscapeParameters parameters;
        raytracer::Landscape landscape;
        bool dug{};
        std::vector<FormOperandModel> cuts;
        std::unique_ptr<const raytracer::CutMesh> cut;
        LandscapeTrees trees;
        std::vector<FelledTree> felled;
        bool settled{};
    };
}
