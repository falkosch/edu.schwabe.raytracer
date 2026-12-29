#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The water vapour (g / m^3) of air of the temperature and the relative humidity (0 to 1), by the fit that FLIR's
    // cameras take (Minkina and Dudzik 2009): 17.1 in saturated air of 20 degrees Celsius
    [[nodiscard]] Float waterVapour(Float kelvin, Float relativeHumidity) noexcept;
}
