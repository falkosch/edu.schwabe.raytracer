#include "raytracing/shading/sky/air_transmittance.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer::sky
{
    Float8 airTransmittance(const Float height, const Float turbidity, const Float8& wavelengths) noexcept
    {
        const auto sine = clamp(height, Zero<Float>(), One<Float>());
        const auto degrees = std::asin(sine) * static_cast<Float>(180) * ReciprocalPi<Float>();
        const auto airMass = One<Float>()
            / (sine
               + static_cast<Float>(0.50572)
                   * std::pow(degrees + static_cast<Float>(6.07995), static_cast<Float>(-1.6364)));
        const auto micrometers = wavelengths * Float8(static_cast<Float>(1e-3));
        const auto molecules = Float8(static_cast<Float>(0.008735)) * pow(micrometers, static_cast<Float>(-4.08));
        const auto haze = max(
            static_cast<Float>(0.04608) * turbidity - static_cast<Float>(0.04586), Zero<Float>()
        );
        const auto particles = Float8(haze) * pow(micrometers, static_cast<Float>(-1.3));
        return exp(-(molecules + particles) * Float8(airMass));
    }
}
