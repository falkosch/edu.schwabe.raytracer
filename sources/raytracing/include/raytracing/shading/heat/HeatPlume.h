#pragma once

#include <vectorization.h>

#include <limits>

namespace raytracer
{
    using namespace vectorization;

    // What is warmer than the air and gives it heat: a candle, a lamp, a heater, a kettle. The air it warms rises
    // above it (HeatPlumes)
    struct HeatPlume
    {
        // The middle of its top, in the scene's units, where the warm air leaves it
        Float4 top{Zero<Float4>()};

        // Where the ray of a surface ends that looks for it: a little above the top (what lies in between takes the
        // warm air in its place)
        Float4 source{Zero<Float4>()};

        // The watts that it gives to the air
        Float power{};

        // How wide it is, in metres: 0 a point, a flame
        Float diameter{};

        // The kelvins that its air is warmer than the rest at most: its own surface's. A flame's by default (900:
        // Heskestad)
        Float excess{static_cast<Float>(900)};
    };
}
