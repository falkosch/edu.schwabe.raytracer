#pragma once

#include "MeshMaterialModel.h"

#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What came of a kind of plants on an object's landscape, for the explorer: how many there are, what their forms
    // take (meshes, shared by all of them) and the materials of their mesh as its file or its tree describes them
    struct CompiledPlantsInfo
    {
        ASizeT count{};
        ASizeT bytes{};
        std::vector<MeshMaterialModel> meshMaterials;
    };
}
