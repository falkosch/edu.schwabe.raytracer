#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The air of 8 plumes at a point (HeatPlumes::at), one per lane: how many kelvins warmer than the rest it is, and
    // how fast it rises (m/s); both 0 outside a plume
    struct PlumeAir
    {
        Float8 excess{Zero<Float8>()};
        Float8 speed{Zero<Float8>()};
    };
}
