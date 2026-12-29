#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The stars of a sky (raytracer::sky::StarField): generated from a seed, as many of each brightness and colour as
    // the Earth's sky has. The place and the time turn them about the planet's axis
    struct StarsModel
    {
        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        // Other stars and clouds
        int seed{1};
        // The factor of their light: 1 as faint as beside the day's sky, under the sky's exposure
        Float brightness{One<Float>()};
        // How much the faint ones gather in a band, the galaxy that they are part of: 0 as many everywhere, 1 as in
        // the Milky Way
        Float galaxy{One<Float>()};
        // How the band lies in the sky (degrees): how far its plane is tilted against the planet's equator (0 to 180),
        // the right ascension at which it crosses the equator northwards, and how far along the band from there its
        // middle lies, where it is brightest. The defaults are the Milky Way's from the Earth (62.87, 282.86, -32.93)
        Float galaxyTilt{static_cast<Float>(62.87)};
        Float galaxyNode{static_cast<Float>(282.86)};
        Float galaxyCenter{static_cast<Float>(-32.93)};

        [[nodiscard]] bool operator==(const StarsModel& other) const noexcept = default;
    };
}
