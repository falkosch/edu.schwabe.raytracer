#pragma once

#include "Vector3.h"

namespace scenemodel
{
    using namespace vectorization;

    // What the raytracer's scene knows of an object of the model, for the explorer: whether it was compiled (a mesh
    // file may be missing), the faces of its form and its bounds in the world (infinite for planes)
    struct CompiledObjectInfo
    {
        bool compiled{};
        ASizeT faces{};
        bool infinite{};
        Vector3 boundsMin{};
        Vector3 boundsMax{};
    };
}
