#include "raytracing/shading/heat/water_vapour.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer
{
    Float waterVapour(const Float kelvin, const Float relativeHumidity) noexcept
    {
        constexpr auto ZeroCelsius = static_cast<Float>(273.15);
        // (above it boils, and the fit grows without a bound)
        constexpr auto Boiling = static_cast<Float>(100);
        const auto celsius = min(kelvin - ZeroCelsius, Boiling);
        const auto exponent = static_cast<Float>(1.5587)
            + celsius * (static_cast<Float>(0.06939)
                + celsius * (static_cast<Float>(-0.00027816) + celsius * static_cast<Float>(0.00000068455)));
        return clamp(relativeHumidity, Zero<Float>(), One<Float>()) * std::exp(exponent);
    }
}
