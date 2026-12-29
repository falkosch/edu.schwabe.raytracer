#include "raytracing/shading/heat/radiometer.h"
#include "../../../stdafx.h"

namespace raytracer
{
    static constexpr auto First = static_cast<Float>(350);
    static constexpr auto Width = static_cast<Float>(750);

    std::shared_ptr<const spectral::SensorResponse> radiometer() noexcept
    {
        static const auto Response = spectral::SensorResponse(
            spectral::WavelengthRange{First, Width}, First, Width, std::vector{One<Float>(), One<Float>()}
        );
        return {std::shared_ptr<const spectral::SensorResponse>(), &Response};
    }

    Float wattsPerLux() noexcept
    {
        // the lumens of a watt at 555 nm, and the integral of the luminosity function (CIE 1931's y-bar, nm)
        constexpr auto MostEfficacy = static_cast<Float>(683);
        constexpr auto LuminosityIntegral = static_cast<Float>(106.857);
        return Width / (MostEfficacy * LuminosityIntegral);
    }
}
