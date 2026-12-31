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

    Float8 AirDepth::along(const AirPath& path, const Float distance) const noexcept
    {
        return through(lengthsAlong(path, distance));
    }

    Float8 AirDepth::through(const Lengths& lengths) const noexcept
    {
        return molecules * Float8(lengths.molecules) + haze * Float8(lengths.haze);
    }

    AirDepth::Lengths AirDepth::lengthsAlong(const AirPath& path, const Float toEnd) noexcept
    {
        // (a branch: few ways end in a pit below the ground, whose air is as dense as that on the ground)
        auto distance = toEnd;
        if (path.heightAt(toEnd) < Zero<Float>())
        {
            distance = path.startHeight() > Zero<Float>() ? min(path.fallsTo(Zero<Float>()), toEnd) : Zero<Float>();
        }
        const auto inPit = toEnd - distance;
        constexpr auto Sixth = static_cast<Float>(1.0 / 6.0);
        const auto start = path.startHeight();
        const auto sine = y(path.direction());
        const auto end = max(path.heightAt(distance), Zero<Float>());
        const auto there = path.sineAt(distance);
        const auto middle = max(path.heightAt(Half<Float>() * distance), Zero<Float>());
        const auto heights = Float4(start, middle, end, start);
        const auto span = max(start, end) - min(min(start, end), middle);
        const auto lengthThrough = [&](const Float thinning)
        {
            // where the air's density changes little by its mean (Simpson's rule), as little is left of the difference
            // of two long ways there
            if (span < static_cast<Float>(3) * thinning)
            {
                const auto densities = exp(-heights / Float4(thinning));
                return distance / thinning * Sixth
                    * dot3(densities, Float4(One<Float>(), static_cast<Float>(4), One<Float>(), Zero<Float>()));
            }
            // else the air before one of its ends as the light from outside meets it, less that before the other: seen
            // against its direction where it still falls, else along it
            return max(
                there < Zero<Float>() ? slantFrom(end, -there, thinning) - slantFrom(start, -sine, thinning)
                                      : slantFrom(start, sine, thinning) - slantFrom(end, there, thinning),
                Zero<Float>()
            );
        };
        return {
            lengthThrough(MoleculesHeight) + inPit / MoleculesHeight, lengthThrough(HazeHeight) + inPit / HazeHeight
        };
    }

    Float sineAtHeight(const Float sine, const Float height) noexcept
    {
        // (the ray's distance from the planet's middle at its nearest stays the same)
        const auto part = PlanetRadius / (PlanetRadius + height);
        const auto level = max(One<Float>() - sine * sine, Zero<Float>());
        return vectorization::sqrt(max(One<Float>() - part * part * level, Zero<Float>()));
    }
}
