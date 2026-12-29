#pragma once

#include <vectorization.h>

#include <optional>

namespace raytracer
{
    using namespace vectorization;

    // What a scene's objects stand in as a thermal camera sees it (kelvin): the air, whose temperature every object
    // and the ground beyond them has that isn't given one and that nothing warms or cools (SurfaceBalance), and the
    // light of the surroundings that no ray gathers
    struct HeatSurroundings
    {
        // 20 degrees Celsius
        Float air{static_cast<Float>(293.15)};

        // An open sky's apparent temperature at the zenith, tens of degrees below the air's when it is clear: towards
        // the horizon the rays pass more air and see its temperature. None: a room, at the air's temperature
        std::optional<Float> sky;

        // What passes from a surface to the air per square metre and kelvin (W / (m^2 K)): 2.8 in still air, 3 more per
        // metre per second of wind (Watmuff et al. 1977, without the heat radiation, which SurfaceBalance has apart)
        Float convection{static_cast<Float>(2.8)};
        static constexpr auto ConvectionPerWind = static_cast<Float>(3);

        // The lux under which a white surface shows as white (the radiance 1): how much power the scene's light has,
        // which warms what absorbs it. 0: light warms nothing
        Float illuminance{};
    };
}
