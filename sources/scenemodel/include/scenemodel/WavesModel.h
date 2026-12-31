#pragma once

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The waves that a wind raises on water, as the height of its bumps (raytracer::WaterWavesShader): in lengths of
    // the scene (HeatModel::unitsPerMeter), at its places, so that all water with the same waves is one
    struct WavesModel
    {
        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        // The wind 10 m above the water in m/s: 1 a breath, 5 a breeze, 17 a gale; 0: none, the water is still
        Float wind{static_cast<Float>(5)};
        // Where it comes from, in degrees from -z (north) over +x (east): 270 from the west
        Float direction{static_cast<Float>(270)};
        // How far it has blown over the water (m, above 0): a pond's waves stay small. None: the open sea
        std::optional<Float> fetch{};
        // Seconds: the waves run on
        Float time{};
        // Other waves of the same kind
        int seed{1};

        [[nodiscard]] bool operator==(const WavesModel&) const = default;
    };
}
