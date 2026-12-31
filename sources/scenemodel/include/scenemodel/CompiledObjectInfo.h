#pragma once

#include "CompiledLandscapeInfo.h"
#include "CompiledTreeInfo.h"
#include "MeshMapsInfo.h"
#include "MeshMaterialModel.h"

#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/SpotGobo.h>
#include <vectorization.h>

#include <memory>
#include <optional>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What the raytracer's scene knows of an object of the model (or of a light's glowing object), for the explorer,
    // the Metrics panel and picking: whether it was compiled (a mesh file may be missing; point and directional lights
    // have no glowing object), the faces of its form, its bounds in the world (infinite for planes), a mesh's KD-tree
    // (its nodes and depth, 0 for other forms) and the materials of its file as the file gives them (an OBJ or glTF
    // file's; none for other meshes and forms) with the maps its mesh took from each (meshMaps, one per file material),
    // a spot light's gobo (nullptr without one or where its image is missing) and a
    // photometric light's profile (nullptr where its file is missing; a light without a glowing object has it too), and
    // of a landscape and a tree what came of it
    struct CompiledObjectInfo
    {
        bool compiled{};
        ASizeT faces{};
        bool infinite{};
        Float3 boundsMin{};
        Float3 boundsMax{};
        ASizeT treeNodes{};
        ASizeT treeDepth{};
        std::vector<MeshMaterialModel> meshMaterials{};
        std::vector<MeshMapsInfo> meshMaps{};
        std::shared_ptr<const raytracer::SpotGobo> gobo{};
        std::shared_ptr<const raytracer::PhotometricProfile> profile{};
        // a light's glowing object: its temperature in degrees Celsius, given or what its own power makes of it
        std::optional<Float> celsius{};
        std::optional<CompiledLandscapeInfo> landscape{};
        std::optional<CompiledTreeInfo> tree{};
    };
}
