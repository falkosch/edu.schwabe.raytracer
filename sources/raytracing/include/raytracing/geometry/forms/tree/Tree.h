#pragma once

#include "../meshes/Mesh.h"

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // A generated tree as the resources hold it: its mesh, how many branches (the trunks among them) and leaves it has,
    // whether TreeParameters::MaxFacets kept some from growing, and how long it took to generate
    struct Tree
    {
        std::shared_ptr<const Mesh> mesh;
        ASizeT branches{};
        ASizeT leaves{};
        bool limited{};
        Float_64 seconds{};
    };
}
