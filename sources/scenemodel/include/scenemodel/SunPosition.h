#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // Where the sun stands in the sky of a place: its elevation above the horizon (negative below it) and its azimuth
    // from north towards east (within [0, 360)), in degrees, and how far away it is, per the orbit's mean distance
    struct SunPosition
    {
        Float elevation{};
        Float azimuth{};
        Float distance{One<Float>()};
    };
}
