#pragma once

#include "FallingTree.h"

#include <raytracing/geometry/forms/landscape/FallPlace.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    // How a tree of its own fell on a landscape: where it stood, on the ground as it was before (w 1), and how it came
    // to lie, both in the landscape's space; no place: others or a clearing held it, and it stands
    struct FelledTree
    {
        FallingTree tree;
        Float4 foot;
        std::optional<raytracer::FallPlace> place;
    };
}
