#pragma once

#include "FormModel.h"
#include "MaterialModel.h"
#include "MeshMaterialModel.h"
#include "PlacementModel.h"
#include "TemperatureModel.h"
#include "TextureTransformModel.h"

#include <string>
#include <vector>

namespace scenemodel
{
    // An object of the scene: its name (what the explorer shows), a note on it, its form, placement and material.
    // A mesh whose file has materials of its own (an OBJ or glTF file's) takes those for the facets that name one, and
    // the object's material for the others; meshMaterials replaces the file's by their names (a name the file doesn't
    // have replaces nothing).
    struct ObjectModel
    {
        std::string name;
        std::string description;
        FormModel form{};
        PlacementModel placement{};
        MaterialModel material{};
        std::vector<MeshMaterialModel> meshMaterials;
        TextureTransformModel textureTransform{};
        TemperatureModel temperature{};

        [[nodiscard]] bool operator==(const ObjectModel&) const = default;
    };
}
