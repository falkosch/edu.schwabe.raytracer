#include "raytracing/shading/sky/air_depth.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer::sky
{
    namespace
    {
        // How much longer than straight up a ray's way is through air that thins to 1/e over the height, all of it from
        // where its sine is this one: Chapman's function by the bound on the complementary error function that is exact
        // straight up and nearly so along the level
        [[nodiscard]] Float slantOf(const Float sine, const Float thinning) noexcept
        {
            const auto perRadius = static_cast<Float>(8) * ReciprocalPi<Float>() / PlanetRadius;
            return Two<Float>() / (sine + vectorization::sqrt(sine * sine + perRadius * thinning));
        }

        // The same from a height, of the air above the ground straight up
        [[nodiscard]] Float slantFrom(const Float height, const Float sine, const Float thinning) noexcept
        {
            if (sine >= Zero<Float>())
            {
                return std::exp(-height / thinning) * slantOf(sine, thinning);
            }
            // down to the lowest point of its way, level there, and up again
            const auto lowest = max(height - Half<Float>() * (PlanetRadius + height) * sine * sine, Zero<Float>());
            return Two<Float>() * std::exp(-lowest / thinning) * slantOf(Zero<Float>(), thinning)
                - std::exp(-height / thinning) * slantOf(-sine, thinning);
        }
    }

    AirDepth AirDepth::of(const Float turbidity, const Float8& wavelengths) noexcept
    {
        const auto micrometers = wavelengths * Float8(static_cast<Float>(1e-3));
        const auto molecules = Float8(static_cast<Float>(0.008735)) * pow(micrometers, static_cast<Float>(-4.08));
        const auto haze = max(
            static_cast<Float>(0.04608) * turbidity - static_cast<Float>(0.04586), Zero<Float>()
        );
        return {molecules, Float8(haze) * pow(micrometers, static_cast<Float>(-1.3))};
    }

    Float8 AirDepth::fromOutside(const Float height, const Float sine) const noexcept
    {
        return molecules * Float8(slantFrom(height, sine, MoleculesHeight))
            + haze * Float8(slantFrom(height, sine, HazeHeight));
    }

    Float8 AirDepth::upTo(const Float height, const Float sine) const noexcept
    {
        const auto there = sineAtHeight(sine, height);
        const auto between = [&](const Float thinning)
        {
            return max(slantOf(sine, thinning) - slantFrom(height, there, thinning), Zero<Float>());
        };
        return molecules * Float8(between(MoleculesHeight)) + haze * Float8(between(HazeHeight));
    }

    Float sineAtHeight(const Float sine, const Float height) noexcept
    {
        // (the ray's distance from the planet's middle at its nearest stays the same)
        const auto part = PlanetRadius / (PlanetRadius + height);
        const auto level = max(One<Float>() - sine * sine, Zero<Float>());
        return vectorization::sqrt(max(One<Float>() - part * part * level, Zero<Float>()));
    }

    Float distanceToHeight(const Float sine, const Float height) noexcept
    {
        const auto reach = height * (Two<Float>() + height / PlanetRadius);
        const auto root = vectorization::sqrt(sine * sine + reach / PlanetRadius);
        return sine + root > Zero<Float>() ? reach / (sine + root) : Zero<Float>();
    }
}
