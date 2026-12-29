#pragma once

#include "OrbitModel.h"

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A sun of the sky (BackgroundModel::sun, suns), by default the Earth's: its light follows from its temperature and
    // its size, a blackbody's
    struct SunModel
    {
        // The Sun's distance from the Earth and its radius (km)
        static constexpr double AstronomicalUnit = 149597870.7;
        static constexpr double SolarRadius = 695700;

        std::string name;
        // Its surface's (K, above 0)
        Float temperature{static_cast<Float>(5772)};
        // km, above 0
        Float radius{static_cast<Float>(SolarRadius)};
        // The factor of its light; 0: no sun
        Float brightness{One<Float>()};
        // A further sun's around the first one, which the planet circles: of the first one's orbit the distance alone
        // counts, its period is the year
        OrbitModel orbit{
            static_cast<Float>(AstronomicalUnit), static_cast<Float>(365.2422), Zero<Float>(), Zero<Float>(),
            Zero<Float>(), Zero<Float>(), Zero<Float>()
        };

        [[nodiscard]] bool operator==(const SunModel& other) const noexcept = default;
    };
}
