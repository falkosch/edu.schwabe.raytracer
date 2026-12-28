#pragma once

#include "GltfFile.h"
#include "GltfTexturePlacement.h"

#include "raytracing/geometry/forms/meshes/MeshMaterial.h"

#include <vectorization.h>

#include <set>
#include <string>

namespace raytracer
{
    // One of a glTF file's materials as a mesh's (MeshMaterial::gltf), its images by the name ("<name>#<index>"), and
    // which of a primitive's texture coordinates they take, placed how: an object's facets have one set, so that of its
    // first image (the base colour's, the normal map's, the roughness's and metalness's, the emission's) is that of
    // all. What it leaves out goes to the warnings.
    [[nodiscard]] MeshMaterial readMaterial(
        const GltfFile& gltf, vectorization::ASizeT index, const std::string& name, GltfTexturePlacement& placement,
        std::set<std::string>& warnings
    );
}
