#pragma once

#include <vectorization.h>

#include <memory>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    class CloudWarmth;
    class SkyCourse;
    class HeatPlumes;

    namespace sky
    {
        class Heavens;
    }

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

        // The clouds before an open sky; null without any
        std::shared_ptr<const CloudWarmth> clouds{};

        // The moons and planets in the sky, which their suns warm; null without any
        std::shared_ptr<const sky::Heavens> heavens{};

        // Whether no air lies before the sky, as in space: it has its temperature all around, below the horizon too
        bool withoutAir{};

        // What the wind takes from a surface per square metre and kelvin (W / (m^2 K)): 3 per metre per second (Watmuff
        // et al. 1977, without the heat radiation, which SurfaceBalance has apart)
        Float convection{};
        static constexpr auto ConvectionPerWind = static_cast<Float>(3);

        // How much of still air's own flow there is, which warm surfaces start (SurfaceBalance::rising): all of it at
        // the Earth's pressure, none in a vacuum
        Float buoyancy{One<Float>()};

        // The course of the air's temperature over the day: a wave of this many kelvins to either side of its mean, the
        // warmest at 15 o'clock, and the solar time now (hours). The temperature above is that of now; what follows it
        // late (HeatConduction) has some of the hours before. 0: the same all day
        Float dailySwing{};
        Float hour{static_cast<Float>(12)};
        static constexpr auto WarmestHour = static_cast<Float>(15);

        // The physical sky's way over the last day, whose light warmed the surfaces then; null without one
        std::shared_ptr<const SkyCourse> skyCourse{};

        // The warm air that rises from what is warmer than the air; null where nothing is, or in wind
        std::shared_ptr<const HeatPlumes> plumes{};

        // How many of the scene's units a metre has
        Float unitsPerMeter{One<Float>()};

        // The water vapour in the air (g / m^3), which takes heat radiation on its way (HeatContext::passedByAir): 9 at
        // 20 degrees Celsius and a relative humidity of 50 %. None: a vacuum, which takes nothing
        std::optional<Float> waterVapour{};

        // The lux under which a white surface shows as white (the radiance 1): how much power the scene's light has,
        // which warms what absorbs it. 0: light warms nothing
        Float illuminance{};
    };
}
