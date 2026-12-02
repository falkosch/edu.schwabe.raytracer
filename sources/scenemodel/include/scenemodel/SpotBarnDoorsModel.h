#pragma once

#include "Vector2.h"

namespace scenemodel
{
    using namespace vectorization;

    // A spot light's barn doors: a rectangular opening of the size (its full size along the shutter's sides u and v)
    // the distance in front of the shutter, the flaps running to it from the shutter's bounding rectangle
    struct SpotBarnDoorsModel
    {
        Vector2 size{0.2f, 0.2f};
        Float distance{0.1f};

        bool operator==(const SpotBarnDoorsModel& other) const = default;
    };
}
