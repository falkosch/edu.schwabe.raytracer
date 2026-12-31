#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The planet's radius (m)
    constexpr auto PlanetRadius = static_cast<Float>(6371000);

    // How much of the light the clear air above the ground takes straight upwards, as optical depths at 8 wavelengths:
    // its molecules' and its haze's part (Preetham et al. 1999), which thins faster with the height
    struct AirDepth
    {
        // The heights (m) over which each thins to 1/e
        static constexpr auto MoleculesHeight = static_cast<Float>(8400);
        static constexpr auto HazeHeight = static_cast<Float>(1250);

        Float8 molecules;
        Float8 haze;

        // The air of the turbidity at the wavelengths (nm)
        [[nodiscard]] static AirDepth of(Float turbidity, const Float8& wavelengths) noexcept;

        // The depth along a ray of light that comes from outside the air to a height (m), from a direction of the
        // height above the level there (its sine). Below 0 the ray has passed the lower air beyond the horizon, and
        // where it would meet the ground it is as deep as along the ground
        [[nodiscard]] Float8 fromOutside(Float height, Float sine) const noexcept;

        // The depth between the ground and a height (m) in a direction of that sine, 0 or more
        [[nodiscard]] Float8 upTo(Float height, Float sine) const noexcept;
    };

    // The sine of the direction's height above the level at a height (m) that it reaches from the ground (the level
    // turns with the planet)
    [[nodiscard]] Float sineAtHeight(Float sine, Float height) noexcept;

    // The distance (m) at which a direction of that sine reaches a height (m) above where it starts, 0 or more
    [[nodiscard]] Float distanceToHeight(Float sine, Float height) noexcept;
}
