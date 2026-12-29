#include "raytracing/shading/heat/HeatContext.h"
#include "../../../stdafx.h"

namespace raytracer
{
    // The second radiation constant hc / k (nanometres times kelvins, CODATA 2018)
    static constexpr auto SecondRadiation = static_cast<Float>(1.438776877e7);

    HeatContext::HeatContext(
        const Float8& wavelengths, const HeatSurroundings& surroundings, std::shared_ptr<const SpectralContext> lightIn
    ) noexcept
        : exponents(Float8(SecondRadiation) / wavelengths),
          references(exp(exponents / Float8(ReferenceTemperature)) - One<Float8>()), heatSurroundings(surroundings),
          light(std::move(lightIn)), air(blackbody(surroundings.air)), skyLogarithms(Zero<Float8>()),
          openSky(surroundings.sky.has_value())
    {
        if (openSky)
        {
            // (a sky as warm as the air is opaque)
            constexpr auto LeastPassed = static_cast<Float>(1e-6);
            const auto emissivity = blackbody(*surroundings.sky).data / max(air.data, Epsilon<Float8>());
            skyLogarithms = log(clamp(One<Float8>() - emissivity, Float8(LeastPassed), One<Float8>()));
        }
    }

    const HeatSurroundings& HeatContext::getHeatSurroundings() const noexcept
    {
        return heatSurroundings;
    }

    const SpectralContext* HeatContext::getLight() const noexcept
    {
        return light.get();
    }

    spectral::Spectrum HeatContext::blackbody(const Float kelvin) const noexcept
    {
        if (!(kelvin > Zero<Float>()))
        {
            return spectral::Spectrum::zero();
        }
        // (a temperature near 0 overflows the exponential: nothing is left)
        return spectral::Spectrum{references / (exp(exponents / Float8(kelvin)) - One<Float8>())};
    }

    const spectral::Spectrum& HeatContext::surroundings() const noexcept
    {
        return air;
    }

    spectral::Spectrum HeatContext::excess(const Float kelvin) const noexcept
    {
        return blackbody(kelvin) - air;
    }

    spectral::Spectrum HeatContext::backgroundExcess(const Float4& direction) const noexcept
    {
        const auto sine = y(direction);
        if (!openSky || !(sine > Zero<Float>()))
        {
            return spectral::Spectrum::zero();
        }
        return spectral::Spectrum{-air.data * exp(skyLogarithms / Float8(sine))};
    }

    spectral::SpectralVector HeatContext::passedBySky(const Float4& direction) const noexcept
    {
        if (!openSky)
        {
            return One<spectral::SpectralVector>();
        }
        const auto sine = y(direction);
        return sine > Zero<Float>() ? exp(skyLogarithms / Float8(sine)) : Zero<spectral::SpectralVector>();
    }
}
