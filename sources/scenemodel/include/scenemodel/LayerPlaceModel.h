#pragma once

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // Where a layer of a channel covers those below it (ChannelModel::layers, raytracer::LayerPlace), in the scene:
    // snow above a height, grass where it is flat, lichen in patches. Everywhere by default
    struct LayerPlaceModel
    {
        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        // From and up to a height (the scene's y; none: no limit), blending over a range of that length, half of it to
        // each side
        std::optional<Float> lowest;
        std::optional<Float> highest;
        Float heightBlend{Zero<Float>()};
        // From and up to a slope in degrees: 0 level ground, 90 a wall, 180 a ceiling, by the surface with its bumps;
        // blending over that many degrees. 0 and 180 are no limits
        Float flattest{Zero<Float>()};
        Float steepest{static_cast<Float>(180)};
        Float slopeBlend{Zero<Float>()};
        // The share of the surface within these limits that it covers, 0 to 1: in patches of about that size (scene
        // units), or mixed evenly with what lies below (0). How soft the patches' edges are, 0 (sharp) to 1, and the
        // seed: other patches
        Float cover{One<Float>()};
        Float patchSize{Zero<Float>()};
        Float patchSoftness{static_cast<Float>(0.2)};
        int seed{1};

        // Whether it covers its share in patches
        [[nodiscard]] bool patched() const noexcept;

        [[nodiscard]] bool operator==(const LayerPlaceModel& other) const noexcept = default;
    };
}
