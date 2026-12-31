#pragma once

#include "CloudLayer.h"
#include "CloudSurroundings.h"
#include "CloudView.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // The clouds of a sky, layer above layer, as a ray from the ground sees them. Through a thick layer it marches, 7
    // segments at a time, the density linear along each, so that no step shows in the image; a thin one it meets at
    // 8 points along its width.
    // Their light: what the suns and moons send through the air to them (from below too, after sunset: the lower the
    // light, the redder), the sky and the ground. Once scattered light by the droplets' phase function; the light
    // that a few turns by small angles still leave with its direction by a broader one, through a thinner cloud
    // (delta-Eddington); and what has lost its direction by the two-stream solution of a slab that is as deep on
    // either side of the place, along the light, as the cloud is
    class Clouds
    {
    public:
        // More lights than these don't count: the brightest do
        static constexpr ASizeT MaxLights = 8;

        // layers: in any order
        Clouds(std::vector<std::shared_ptr<const CloudLayer>> layers, CloudSurroundings surroundings);

        [[nodiscard]] bool empty() const noexcept;

        // The layers, the lowest first
        [[nodiscard]] const std::vector<std::shared_ptr<const CloudLayer>>& getLayers() const noexcept;

        [[nodiscard]] const CloudSurroundings& getSurroundings() const noexcept;

        // Towards a unit direction, by a ray of the angle (radians)
        [[nodiscard]] CloudView view(const Float4& direction, Float spread) const noexcept;

        // The share of the light from the unit direction that reaches 8 places (m, y up from the ground)
        [[nodiscard]] Float8 passes(const Float3x8& places, const Float4& direction) const noexcept;

        // The share of the light from the upper half of the sky that passes on average
        [[nodiscard]] Float meanTransmittance() const noexcept;

    private:
        // What a layer scatters towards a ray, before the light's spectra: per light at the layer's base and at its
        // top, of the sky's light from above and the light from below
        struct Scattered
        {
            std::array<Float, MaxLights> atBase{};
            std::array<Float, MaxLights> atTop{};
            Float fromAbove{};
            Float fromBelow{};
            Float transmittance{One<Float>()};
            // how far away it is on average
            Float distance{};
        };

        std::vector<std::shared_ptr<const CloudLayer>> layers;
        CloudSurroundings surroundings;

        void march(const CloudLayer& layer, const Float4& direction, Float spread, Scattered& scattered) const noexcept;
        void meet(const CloudLayer& layer, const Float4& direction, Float spread, Scattered& scattered) const noexcept;

        // A light's on a surface facing it at a height, in a direction of the sine there
        [[nodiscard]] HosekWilkieSky::BandBlocks
        lightAt(const CloudLight& light, Float height, Float sine) const noexcept;
    };
}
