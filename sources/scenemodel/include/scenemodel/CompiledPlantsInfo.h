#pragma once

#include "MeshMaterialModel.h"

#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What came of a kind of plants on an object's landscape, for the explorer: how many there are, of them dead ones
    // that stand and trees that a storm broke or uprooted, how many meshes they share and what those take, and the
    // materials of these as their file or their trees describe them, each name once
    struct CompiledPlantsInfo
    {
        ASizeT count{};
        ASizeT dead{};
        ASizeT snapped{};
        ASizeT uprooted{};
        ASizeT meshes{};
        ASizeT bytes{};
        std::vector<MeshMaterialModel> meshMaterials;
    };
}
