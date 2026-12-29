#pragma once

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // What a scene's objects stand in as a thermal camera sees it, temperatures in degrees Celsius. The other sensors'
    // images don't change by it
    struct HeatModel
    {
        // The air and the ground beyond the scene. Objects without a temperature of their own have it where nothing
        // warms or cools them: the light they absorb, what glows in them, the sky, warmer objects around
        Float air{static_cast<Float>(20)};

        // An open sky's apparent temperature at the zenith: about 40 degrees below the air's when it is clear and dry,
        // 10 to 20 in moist air, the air's below thick clouds; warmer towards the horizon. None: a clear one's where
        // the background is a physical sky, else a room, as warm as its air all around (SceneCompiler::skyTemperature)
        std::optional<Float> sky;

        // The wind in metres per second, which carries heat away from surfaces that are warmer than the air
        Float wind{};

        // The lux under which a white surface shows as white, which tell how much power the scene's light has: 500 in
        // an office, 50 in a living room, 100000 in the sun; 0 for light that warms nothing. None: what a physical
        // sky's exposure says, else 500 (SceneCompiler::whiteIlluminance)
        std::optional<Float> whiteIlluminance;

        // How many of the scene's units a metre has: how far heat gets in the objects, and how much air is in between
        Float unitsPerMeter{One<Float>()};

        // By how many degrees the air's temperature changes over the day, from the coldest hour before the sun rises to
        // the warmest, 15 o'clock; the air above is that of the sky's time. Without a physical sky it has no effect
        Float dailyRange{};

        // The air's relative humidity in percent: vapour takes heat radiation on its way, 6 % over 100 m on a mild day
        Float humidity{static_cast<Float>(50)};

        [[nodiscard]] bool operator==(const HeatModel&) const noexcept = default;
    };
}
