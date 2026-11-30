#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // What the raytracer's scene knows of an object of the model (or of a light's glowing object), for the explorer,
    // the Metrics panel and picking: whether it was compiled (a mesh file may be missing; point and directional lights
    // have no glowing object), the faces of its form, its bounds in the world (infinite for planes) and a mesh's
    // KD-tree (its nodes and depth, 0 for other forms)
    struct CompiledObjectInfo
    {
        bool compiled{};
        ASizeT faces{};
        bool infinite{};
        Float3 boundsMin{};
        Float3 boundsMax{};
        ASizeT treeNodes{};
        ASizeT treeDepth{};
    };
}
