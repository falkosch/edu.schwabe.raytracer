#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // A planet's rings: ice and dust around its equator, denser and thinner from ring to ring
    struct BodyRings
    {
        // Where they begin and end, in the planet's radii from its middle (Saturn's: 1.24 to 2.27)
        Float inner{static_cast<Float>(1.24)};
        Float outer{static_cast<Float>(2.27)};
        // What their grains reflect (linear sRGB)
        Float4 color{zeroW(Float4(static_cast<Float>(0.6)))};
        // The share of the light straight through them that the densest ring takes, within [0, 1)
        Float opacity{static_cast<Float>(0.9)};
    };
}
