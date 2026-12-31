#pragma once

#include "../AirPath.h"
#include "CloudCover.h"
#include "CloudLayer.h"
#include "CloudSurroundings.h"
#include "CloudView.h"

#include <vectorization.h>

#include <memory>
#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // The clouds of a sky, layer above layer, as a ray from the ground, from above them or from inside sees them.
    // Through a thick layer it marches, 7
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

        // The height (m) from which on there are any, with what falls from them, and the clouds alone
        [[nodiscard]] Float lowest() const noexcept;
        [[nodiscard]] Float lowestBase() const noexcept;

        // How much of them lies above a height: all from below, none from above, by what each layer hides
        [[nodiscard]] Float shareAbove(Float height) const noexcept;

        // Along a way, by a ray of the angle (radians)
        [[nodiscard]] CloudView view(const AirPath& path, Float spread) const noexcept;

        // What they hide from a thermal camera's ray of the angle along a way, for less work: their light
        // isn't asked for. At 8 to 14 micrometres droplets and ice take about half of what they do of light (Garnier
        // et al. 2015, Shaw and Nugent 2013), and shine as black bodies
        [[nodiscard]] CloudCover cover(const AirPath& path, Float spread) const noexcept;

        // The share of a lamp's light that passes along a way through them
        [[nodiscard]] Float passesAlong(const AirPath& path) const noexcept;

        // The share of the light from the unit direction that reaches the ground on average
        [[nodiscard]] Float meanPassed(const Float4& direction) const noexcept;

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

        // What of a layer a way goes through: a thin one's sheet, at its middle, a thick one's clouds, or what falls
        // from either
        enum class Part
        {
            Sheet,
            Clouds,
            Falling
        };

        // Where it does, and whether it comes from above
        struct Passage
        {
            Float from;
            Float to;
            bool downwards;
            Part part;
        };

        std::vector<std::shared_ptr<const CloudLayer>> layers;
        CloudSurroundings surroundings;

        // What they hide along a way, taking this much of what they take of light
        [[nodiscard]] CloudCover coverOf(const AirPath& path, Float spread, const Float8& taking) const noexcept;

        // Marches through such a part but a sheet, by steps as long as its shapes allow. visit: takes 8 points where
        // there is something, one step apart, the first the last of those before (their places, how far away they are,
        // how much they take per metre, the step), and says whether to go on
        template <typename Visit>
        static void stepThrough(
            const CloudLayer& layer, const AirPath& path, const Passage& passage, Float spread, Visit&& visit
        ) noexcept;

        // Calls visit with each layer that the way goes through, in the way's order, and its passage, until it says no
        template <typename Visit>
        void overLayers(const AirPath& path, Visit&& visit) const noexcept;

        void march(
            const CloudLayer& layer, const AirPath& path, const Passage& passage, Float spread, Scattered& scattered
        ) const noexcept;
        void meet(
            const CloudLayer& layer, const AirPath& path, const Passage& passage, Float spread, Scattered& scattered
        ) const noexcept;

        // A light's on a surface facing it at a height, in a direction of the sine there
        [[nodiscard]] HosekWilkieSky::BandBlocks
        lightAt(const CloudLight& light, Float height, Float sine) const noexcept;
    };
}
