#pragma once

#include <vectorization.h>

#include <limits>

namespace raytracer
{
    using namespace vectorization;

    // What raises the waves on water (WaterWaves)
    struct WaveConditions
    {
        // The wind 10 m above the water (m/s), and where it comes from: degrees from -z over +x
        Float wind{static_cast<Float>(5)};
        Float direction{static_cast<Float>(270)};
        // How far it has blown over the water (m): waves grow on the way, a pond's stay small. Infinity: the open sea
        Float fetch{std::numeric_limits<Float>::infinity()};
        // Seconds: they move
        Float time{};
        // Others of the same kind
        UInt_32 seed{1};
        // How many of the scene's units a metre has (above 0)
        Float unitsPerMeter{One<Float>()};

        [[nodiscard]] bool operator==(const WaveConditions& other) const noexcept = default;
    };
}
