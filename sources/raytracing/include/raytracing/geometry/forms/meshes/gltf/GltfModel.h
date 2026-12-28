#pragma once

#include "../MeshMaterial.h"
#include "../ObjModel.h"

#include <primitives.h>

#include <string>
#include <vector>

namespace raytracer
{
    // What a glTF file holds for a mesh: the triangles of its scene
    struct GltfModel
    {
        // The triangles as an OBJ file's, the nodes' transforms applied: positions, texture coordinates (v = 0 at the
        // image's bottom, the materials' texture transforms applied) and normals (none where the file has none: flat).
        // A facet's material is 1 + its index in materials, 0 for a primitive without one
        ObjModel mesh;

        // The file's tangents of each facet's corners, the bitangent's side in the first one's w (FacetTangents); 0
        // there for the facets without. Empty where no facet has any that a normal map needs
        std::vector<primitives::Facet> tangents;

        // All of the file's materials, each under a name of its own
        std::vector<MeshMaterial> materials;

        // What the file asks for and the model leaves out, a sentence each
        std::vector<std::string> warnings;
    };
}
