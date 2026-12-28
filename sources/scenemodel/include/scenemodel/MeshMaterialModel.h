#pragma once

#include "MaterialModel.h"

#include <string>

namespace scenemodel
{
    // A material of a mesh's file (an OBJ file's material library, a glTF file) by the name the file gives it: what the
    // scene replaces it with, or what the file makes of it (CompiledObjectInfo::meshMaterials)
    struct MeshMaterialModel
    {
        std::string name;
        MaterialModel material{};

        [[nodiscard]] bool operator==(const MeshMaterialModel&) const = default;
    };
}
