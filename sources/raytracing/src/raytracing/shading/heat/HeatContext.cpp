#include "raytracing/shading/heat/HeatContext.h"
#include "../../../stdafx.h"

#include "raytracing/shading/heat/CloudWarmth.h"
#include "raytracing/shading/sky/Heavens.h"

#include <cmath>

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
          openSky(surroundings.sky && !surroundings.withoutAir)
    {
        if (surroundings.sky && surroundings.withoutAir)
        {
            spaceExcess = excess(*surroundings.sky);
        }
        if (openSky)
        {
            // (a sky as warm as the air is opaque)
            constexpr auto LeastPassed = static_cast<Float>(1e-6);
            const auto emissivity = blackbody(*surroundings.sky).data / max(air.data, Epsilon<Float8>());
            skyLogarithms = log(clamp(One<Float8>() - emissivity, Float8(LeastPassed), One<Float8>()));
        }
        if (surroundings.waterVapour && surroundings.unitsPerMeter > Zero<Float>())
        {
            const auto vapour = vectorization::sqrt(max(*surroundings.waterVapour, Zero<Float>()));
            const auto perRootMeter = Float2(static_cast<Float>(0.006569), static_cast<Float>(0.01262))
                - Float2(static_cast<Float>(0.002276), static_cast<Float>(0.00667)) * Float2(vapour);
            airExponents = perRootMeter / Float2(vectorization::sqrt(surroundings.unitsPerMeter));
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

    spectral::Spectrum HeatContext::backgroundExcess(
        const Float4& direction, const Float spread, const bool gathers, const Float4& from
    ) const noexcept
    {
        const auto hasBodies = heatSurroundings.heavens != nullptr;
        if (spaceExcess)
        {
            return hasBodies ? spectral::Spectrum{spaceExcess->data + heatOfBodies(direction, spread)} : *spaceExcess;
        }
        const auto sine = y(direction);
        const auto& clouds = heatSurroundings.clouds;
        if (!openSky || (!(sine > Zero<Float>()) && (!clouds || gathers || !(y(from) > Zero<Float>()))))
        {
            return spectral::Spectrum::zero();
        }
        const auto beyond = hasBodies && sine > Zero<Float>() ? heatOfBodies(direction, spread) - air.data : -air.data;
        const auto clear = sine > Zero<Float>() ? spectral::Spectrum{beyond * exp(skyLogarithms / Float8(sine))}
                                                : spectral::Spectrum::zero();
        if (!clouds)
        {
            return clear;
        }
        const auto path = sky::AirPath(direction, from);
        const auto cover = clouds->cover(path, spread, gathers);
        // (a branch: the ways between clouds need no exponentials)
        return cover.share > Zero<Float>() ? clear * (One<Float>() - cover.share) + excessOf(cover, path) : clear;
    }

    spectral::SpectralVector HeatContext::heatOfBodies(const Float4& direction, const Float spread) const noexcept
    {
        auto sum = Zero<spectral::SpectralVector>();
        auto passed = One<Float>();
        heatSurroundings.heavens->forEachNear(direction, spread, [&](const sky::CelestialBody& body)
        {
            const auto heat = body.heat(direction, spread);
            sum += blackbody(heat.surface).data * Float8(passed * heat.surfaceShare)
                + blackbody(heat.rings).data * Float8(passed * heat.ringShare);
            passed *= heat.passed;
            return passed > Zero<Float>();
        });
        return sum;
    }

    AirVeil HeatContext::veil(const sky::AirPath& path, const Float spread) const noexcept
    {
        if (!openSky || !heatSurroundings.clouds)
        {
            return {};
        }
        const auto cover = heatSurroundings.clouds->cover(path, spread, false);
        if (!(cover.share > Zero<Float>()))
        {
            return {};
        }
        const auto passed = One<Float>() - cover.share;
        return {excessOf(cover, path), spectral::SpectralVector(passed), passed};
    }

    spectral::Spectrum
    HeatContext::excessOf(const sky::CloudCover& cover, const sky::AirPath& path) const noexcept
    {
        constexpr auto PerMeter = static_cast<Float>(0.0065);
        constexpr auto Tropopause = static_cast<Float>(11000);
        constexpr auto VapoursHeight = static_cast<Float>(2000);
        constexpr auto Least = static_cast<Float>(0.01);
        const auto itself = excess(heatSurroundings.air - PerMeter * min(cover.height, Tropopause));
        const auto vapourAbove = [](const Float height) { return std::exp(-height / VapoursHeight); };
        const auto between =
            vectorization::abs(vapourAbove(path.startHeight()) - vapourAbove(cover.height))
            / max(vectorization::abs(y(path.direction())), Least);
        return spectral::Spectrum{itself.data * exp(skyLogarithms * Float8(between)) * Float8(cover.share)};
    }

    Float HeatContext::passedByAir(const Float distance) const noexcept
    {
        if (allTrue(airExponents == Zero<Float2>()))
        {
            return One<Float>();
        }
        constexpr auto Scaling = static_cast<Float>(1.9);
        const auto root = vectorization::sqrt(distance);
        const auto passed = Scaling * std::exp(-root * x(airExponents))
            + (One<Float>() - Scaling) * std::exp(-root * y(airExponents));
        return clamp(passed, Zero<Float>(), One<Float>());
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
