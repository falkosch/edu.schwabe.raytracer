#pragma once

#include "FormKind.h"

#include <raytracing/geometry/forms/BoxTextureMapping.h>

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    struct FormModel
    {
        FormKind kind{FormKind::Sphere};

        // Box: how its faces map textures
        raytracer::BoxTextureMapping boxMapping{raytracer::BoxTextureMapping::PerFace};

        // Mesh: the file in data/meshes, without .off, and the size its largest extent is scaled to (before the
        // placement's scale); 0 keeps the mesh's own size (meshes load with their smallest extent as 1)
        std::string mesh;
        Float fit{};

        bool operator==(const FormModel&) const = default;
    };
}
