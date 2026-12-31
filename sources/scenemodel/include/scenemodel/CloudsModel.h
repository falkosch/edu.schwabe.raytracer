#pragma once

#include <raytracing/shading/sky/clouds/CloudKind.h>

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A layer of clouds in a sky with air (raytracer::sky::CloudLayer), generated from a seed, in metres. The suns and
    // moons light it, and it shades them
    struct CloudsModel
    {
        // The largest seed (the smallest is 0)
        static constexpr int MaxSeed = 1 << 30;

        std::string name;
        // Cumulus: heaps with flat bases; Stratocumulus: a low, broken blanket; Altocumulus: a thin sheet of small
        // puffs; Cirrus: high veils of ice in strands along the wind; Cumulonimbus: towers of thunderstorms with anvils
        raytracer::sky::CloudKind kind{raytracer::sky::CloudKind::Cumulus};
        // Other clouds
        int seed{1};
        // The share of the sky that they cover, 0 to 1
        Float cover{static_cast<Float>(0.4)};
        // How high their base lies above the ground, how thick the layer is and how large its clouds are
        Float height{static_cast<Float>(1200)};
        Float thickness{static_cast<Float>(1500)};
        Float size{static_cast<Float>(1500)};
        // The distance over which light falls to 1/e in the middle of a cloud, as a fog's
        Float distance{static_cast<Float>(25)};
        // What falls from them at their base, in mm of water per hour: rain, from cirrus ice. The air takes it up again
        // on its way: light rain is gone before it reaches the ground (raytracer::sky::Precipitation)
        Float rain{};
        // The wind that carries them from midnight on: its speed (m/s) and where it comes from (degrees from north
        // towards east: 270 a west wind). Cirrus is drawn out along it
        Float windSpeed{static_cast<Float>(8)};
        Float windDirection{static_cast<Float>(270)};

        // A kind's usual layer
        [[nodiscard]] static CloudsModel of(raytracer::sky::CloudKind kind);

        [[nodiscard]] bool operator==(const CloudsModel& other) const noexcept = default;
    };
}
