#include "scenemodel/droplet_heat_share.h"
#include "../stdafx.h"

#include <cmath>
#include <numbers>

namespace scenemodel
{
    Float dropletHeatShare(const Float diameter) noexcept
    {
        if (!(diameter > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // water at 10 micrometres (Hale and Querry 1973)
        constexpr auto Refraction = 1.218 - 1.0;
        constexpr auto Absorption = 0.0508;
        constexpr auto Wavelength = 10.0;
        // the phase that a ray through the middle gains. One value per fog, in double precision: the terms of small
        // droplets all but cancel
        const auto phase =
            2.0 * std::numbers::pi * static_cast<Float_64>(diameter) / Wavelength * Refraction;
        const auto beta = std::atan(Absorption / Refraction);
        const auto decay = std::exp(-phase * Absorption / Refraction);
        const auto ratio = std::cos(beta) / phase;
        const auto efficiency = 2.0 - 4.0 * ratio * decay * std::sin(phase - beta)
            - 4.0 * ratio * ratio * (decay * std::cos(phase - 2.0 * beta) - std::cos(2.0 * beta));
        constexpr auto OfLight = 2.0;
        return static_cast<Float>(std::max(efficiency, 0.0) / OfLight);
    }
}
