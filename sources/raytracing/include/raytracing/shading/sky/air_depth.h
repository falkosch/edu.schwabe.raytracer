#pragma once

#include "AirPath.h"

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

        // How much longer than straight up from the ground a way is through each of them, at every wavelength
        struct Lengths
        {
            Float molecules;
            Float haze;
        };

        // The air of the turbidity at the wavelengths (nm)
        [[nodiscard]] static AirDepth of(Float turbidity, const Float8& wavelengths) noexcept;

        // The depth along a ray of light that comes from outside the air to a height (m), from a direction of the
        // height above the level there (its sine). Below 0 the ray has passed the lower air beyond the horizon, and
        // where it would meet the ground it is as deep as along the ground
        [[nodiscard]] Float8 fromOutside(Float height, Float sine) const noexcept;

        // The depth along a way, up to a distance from its start (m)
        [[nodiscard]] Float8 along(const AirPath& path, Float distance) const noexcept;
        [[nodiscard]] static Lengths lengthsAlong(const AirPath& path, Float distance) noexcept;
        [[nodiscard]] Float8 through(const Lengths& lengths) const noexcept;
    };

    // The sine of the direction's height above the level at a height (m) that it reaches from the ground (the level
    // turns with the planet)
    [[nodiscard]] Float sineAtHeight(Float sine, Float height) noexcept;
}
