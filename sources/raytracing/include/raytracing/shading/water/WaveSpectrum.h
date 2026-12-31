#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How high the waves of each length are that a wind raises on water, and where they run: the spectrum of Elfouhaily
    // et al. 1997, "A unified directional spectrum for long and short wind-driven waves", from the longest ones to the
    // ripples that the surface's tension carries. The lengths are wave numbers k, 2 pi per metre of the wave's length.
    // (In double precision: a surface asks it once per wave as it is made)
    class WaveSpectrum
    {
    public:
        // The wind 10 m above the water (m/s) and how far it has blown over it (m, infinity: the open sea)
        WaveSpectrum(Float_64 wind, Float_64 fetch) noexcept;

        // The variance of the height (m^2) that waves have per wave number (S, their equation 30); 0 without wind
        [[nodiscard]] Float_64 heights(Float_64 waveNumber) const noexcept;

        // How much more of them run along the wind than across it (their Delta, equation 57): their share at an angle
        // to it is (1 + this cos(2 angle)) / 2 pi
        [[nodiscard]] Float_64 alongWind(Float_64 waveNumber) const noexcept;

        // The wave number of the highest waves; 0 without wind
        [[nodiscard]] Float_64 peak() const noexcept;

        // The radians per second by which a wave of the number runs on: by gravity, short ones by the water's tension
        // too
        [[nodiscard]] static Float_64 frequency(Float_64 waveNumber) noexcept;

    private:
        // How fast a wave runs (m/s)
        [[nodiscard]] static Float_64 speed(Float_64 waveNumber) noexcept;

        Float_64 peakNumber{};
        Float_64 peakSpeed{};
        // The wind per the speed of the highest waves (Omega): 0.84 in a sea that has grown up, more in a younger one
        Float_64 age{};
        // The strengths of the long and of the short waves (alpha_p, alpha_m)
        Float_64 longWaves{};
        Float_64 shortWaves{};
        // The peak's height above that of a grown up sea, and its width (gamma, sigma)
        Float_64 enhancement{};
        Float_64 width{};
        // a_m: how much the ripples keep to the wind
        Float_64 ripplesAlong{};
    };
}
