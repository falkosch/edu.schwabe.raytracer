#pragma once

#include "Vector2.h"

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // Where a spot light's beam goes to one of its sides, far from it: angles in degrees from its axis towards the
    // other side and towards the side (negative ones on the other side of the axis)
    struct SpotAngles
    {
        // the light ends there
        Vector2 field{};

        // the light is even there: the same part of the luminaire (the whole emitter, the whole shutter or the barn
        // doors' whole opening) sets it all the way; none where no part does
        std::optional<Vector2> even{};
    };
}
