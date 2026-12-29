#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The unit direction towards a place in the sky: its elevation above the horizon and its azimuth about the vertical
    // (radians: 0 towards -z, pi / 2 towards +x)
    [[nodiscard]] Float4 skyDirection(Float elevation, Float azimuth) noexcept;
}
