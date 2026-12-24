#pragma once

#include <string>

namespace scenemodel
{
    // The images a mesh took from one of its file's materials as part of its shape (raytracer::Mesh::setCutout,
    // setNormalMap), by their names in data/textures; empty where it has none. They stay with the mesh whatever
    // material replaces the file's.
    struct MeshMapsInfo
    {
        std::string cutout;
        std::string normalMap;
    };
}
