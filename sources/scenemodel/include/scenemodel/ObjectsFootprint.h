#pragma once

#include <vectorization.h>

#include <optional>
#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // What the scene's objects of a name take of a landscape: the corners of the boxes around their forms, in the
    // landscape's space (none where no such object has bounds), and the lowest point of those that don't stand on the
    // ground themselves (Anchor::Ground), whose height is given
    struct ObjectsFootprint
    {
        std::vector<Float4> corners;
        std::optional<Float> lowest;
    };
}
