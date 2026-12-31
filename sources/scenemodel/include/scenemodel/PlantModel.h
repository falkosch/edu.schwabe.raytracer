#pragma once

#include "FormModel.h"
#include "MaterialModel.h"
#include "MeshMaterialModel.h"

#include <vector>

namespace scenemodel
{
    // What a plant is, wherever it stands: its form (a tree, or a mesh of one), its material (a tree's bark) and those
    // of its mesh's parts by their names (a tree's leaves, TreeModel::LeavesMaterial), as an object has them
    struct PlantModel
    {
        FormModel form{};
        MaterialModel material{};
        std::vector<MeshMaterialModel> meshMaterials;

        [[nodiscard]] bool operator==(const PlantModel&) const = default;
    };
}
