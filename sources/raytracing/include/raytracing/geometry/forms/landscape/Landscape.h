#pragma once

#include "../meshes/Mesh.h"

#include <vectorization.h>

#include <memory>
#include <optional>
#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // A generated landscape as the resources hold it: its ground as a closed mesh, how low and high that lies, the
    // height of each of its clearings (none where one levels nothing) and how long it took to generate
    struct Landscape
    {
        std::shared_ptr<const Mesh> mesh;
        Float lowest{};
        Float highest{};
        std::vector<std::optional<Float>> clearingHeights;
        Float_64 seconds{};
    };
}
