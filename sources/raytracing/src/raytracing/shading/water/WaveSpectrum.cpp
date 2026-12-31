#include "raytracing/shading/water/WaveSpectrum.h"
#include "../../../stdafx.h"

#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        constexpr auto Gravity = 9.81;
        // The slowest waves there are: 1.7 cm long, 0.23 m/s, longer ones are gravity's and shorter ones the tension's
        constexpr auto SlowestNumber = 370.0;
        constexpr auto SlowestSpeed = 0.23;

        // The wind's friction on the water as a speed (u*; its drag as Wu 1982 has it: 0.38 m/s at 10 m/s, as theirs)
        [[nodiscard]] Float_64 frictionSpeed(const Float_64 wind) noexcept
        {
            return wind * std::sqrt((0.8 + 0.065 * wind) * 1e-3);
        }
    }

    WaveSpectrum::WaveSpectrum(const Float_64 wind, const Float_64 fetch) noexcept
    {
        if (!(wind > 0.0) || !(fetch > 0.0))
        {
            return;
        }
        // (their equations 4 and 37)
        const auto wavesPerWind = Gravity / (wind * wind);
        constexpr auto GrownUp = 0.84;
        constexpr auto GrownUpFetch = 2.2e4;
        age = GrownUp * std::pow(std::tanh(std::pow(wavesPerWind * fetch / GrownUpFetch, 0.4)), -0.75);
        peakNumber = wavesPerWind * age * age;
        peakSpeed = speed(peakNumber);
        longWaves = 6e-3 * std::sqrt(age);
        enhancement = age < 1.0 ? 1.7 : 1.7 + 6.0 * std::log10(age);
        width = 0.08 * (1.0 + 4.0 / (age * age * age));

        const auto friction = frictionSpeed(wind) / SlowestSpeed;
        const auto growth = friction < 1.0 ? std::log(friction) : 3.0 * std::log(friction);
        shortWaves = std::fmax(1e-2 * (1.0 + growth), 0.0);
        ripplesAlong = 0.13 * friction;
    }

    Float_64 WaveSpectrum::speed(const Float_64 waveNumber) noexcept
    {
        return frequency(waveNumber) / waveNumber;
    }

    Float_64 WaveSpectrum::frequency(const Float_64 waveNumber) noexcept
    {
        const auto perSlowest = waveNumber / SlowestNumber;
        return std::sqrt(Gravity * waveNumber * (1.0 + perSlowest * perSlowest));
    }

    Float_64 WaveSpectrum::peak() const noexcept
    {
        return peakNumber;
    }

    Float_64 WaveSpectrum::heights(const Float_64 waveNumber) const noexcept
    {
        if (!(peakNumber > 0.0 && waveNumber > 0.0))
        {
            return 0.0;
        }
        const auto perPeak = waveNumber / peakNumber;
        const auto beside = std::sqrt(perPeak) - 1.0;
        const auto grownUp = std::exp(-1.25 / (perPeak * perPeak));
        const auto peaked = std::pow(enhancement, std::exp(-beside * beside / (2.0 * width * width)));
        const auto cutOff = std::exp(-age / std::sqrt(10.0) * beside);
        const auto own = speed(waveNumber);
        const auto longOnes = 0.5 * longWaves * peakSpeed / own * grownUp * peaked * cutOff;
        const auto besideSlowest = waveNumber / SlowestNumber - 1.0;
        // (the short ones' share fades below the peak too, or a pond's would have waves longer than its longest)
        const auto shortOnes =
            0.5 * shortWaves * SlowestSpeed / own * std::exp(-0.25 * besideSlowest * besideSlowest) * grownUp * peaked;
        return (longOnes + shortOnes) / (waveNumber * waveNumber * waveNumber);
    }

    Float_64 WaveSpectrum::alongWind(const Float_64 waveNumber) const noexcept
    {
        if (!(peakNumber > 0.0 && waveNumber > 0.0))
        {
            return 0.0;
        }
        constexpr auto Least = std::numbers::ln2 / 4.0;
        const auto own = speed(waveNumber);
        return std::tanh(
            Least + 4.0 * std::pow(own / peakSpeed, 2.5) + ripplesAlong * std::pow(SlowestSpeed / own, 2.5)
        );
    }
}
