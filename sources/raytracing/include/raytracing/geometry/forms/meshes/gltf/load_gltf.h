#pragma once

#include "GltfModel.h"

#include <string>

namespace raytracer
{
    // Reads a glTF 2.0 file, .gltf (JSON, its buffers in files beside it or as data URIs) or .glb (binary), by its
    // content: the triangles (lists, strips and fans) of its scene's nodes in the scene's space, and its materials.
    // The materials name their images by the name: "<name>#<index>" (GltfImageName; loadGltfImage reads them).
    //
    // Read: node matrices, or translations, rotations and scales (a mirrored node's facets turned around); accessors
    // of every component type, interleaved, normalized and sparse; the metallic-roughness materials with their images,
    // alpha modes (MASK by its cutoff; BLEND cut out at a half, or clear glass where the factor's alpha is below 1),
    // normal maps, emission; KHR_texture_transform, KHR_mesh_quantization, KHR_materials_emissive_strength,
    // KHR_materials_ior and KHR_materials_transmission (clear glass).
    // Left out, with a warning: skins (the mesh as it is, untransformed, as in its bind pose), morph targets, vertex
    // colours, points and lines, other extensions, and a second set of texture coordinates where the images of one
    // material don't share theirs.
    //
    // False, with the reason in error and an empty model, where the file doesn't read, breaks the format in what is
    // read (indices, ranges and sizes are all checked), requires an extension that isn't one of those above (a
    // compression, for example; materials' extensions only change its look: a warning), or has no triangles.
    [[nodiscard]] bool
    loadGltf(const std::string& filename, const std::string& name, GltfModel& model, std::string& error);
}
