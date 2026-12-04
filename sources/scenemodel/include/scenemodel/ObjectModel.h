#pragma once

#include "FormModel.h"
#include "MaterialModel.h"
#include "PlacementModel.h"
#include "TextureTransformModel.h"

#include <string>

namespace scenemodel
{
    // An object of the scene: its name (what the explorer shows), a note on it, its form, placement and material
    struct ObjectModel
    {
        std::string name;
        std::string description;
        FormModel form{};
        PlacementModel placement{};
        MaterialModel material{};
        TextureTransformModel textureTransform{};

        [[nodiscard]] bool operator==(const ObjectModel&) const = default;
    };
}
