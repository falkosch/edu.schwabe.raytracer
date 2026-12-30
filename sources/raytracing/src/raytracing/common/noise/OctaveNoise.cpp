#include "raytracing/common/noise/OctaveNoise.h"
#include "../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/common/noise/gradient_noise.h"

#include <shading/sampling.h>

namespace raytracer
{
    namespace
    {
        // What the values' deviation comes to: two of them reach 1/2
        constexpr auto Deviation = static_cast<Float>(0.25);

        // How far each octave's origin lies from the point's, at most, in its features
        constexpr auto MostShift = static_cast<Float>(64);

        // The least width, in an octave's features, over which a ridge is rounded: 0 / 0 has no slope
        constexpr auto RidgeRounding = static_cast<Float>(1e-3);

        [[nodiscard]] Float8 frequencies() noexcept
        {
            alignas(YMM_ALIGNMENT) constexpr auto powers = floatArray({1, 2, 4, 8, 16, 32, 64, 128});
            return Float8(powers.data());
        }

        // Numbers from -1 to 1, one per octave
        [[nodiscard]] Float8 randomNumbers(const UInt8_32& seeds, const UInt_32 use) noexcept
        {
            return convert<Float8>(shading::deriveSeeds(seeds, UInt8_32(use)) >> 8u)
                * Float8(static_cast<Float>(1.0 / 8388608.0)) - One<Float8>();
        }

        // How much of each octave a width leaves: the mean over a disc of the width w dims a wave of the frequency f by
        // a bell of w f; this one is as wide and ends, for the largest octave at VanishingWidth
        [[nodiscard]] Float8 shownShares(const Float width, const Float8& powers) noexcept
        {
            constexpr auto Ends = static_cast<Float>(1) / (OctaveNoise::VanishingWidth * OctaveNoise::VanishingWidth);
            const auto left = max(One<Float8>() - Float8(width * width * Ends) * powers * powers, Zero<Float8>());
            return left * left;
        }

        [[nodiscard]] Float8 lengthSquared(const Float3x8& v) noexcept
        {
            return dot(v, v);
        }
    }

    OctaveNoise::OctaveNoise(
        const UInt_32 seed, const ASizeT octaves, const Float gain, const NoiseShape shapeIn
    ) noexcept
        : seeds(shading::deriveSeeds(seed, Zero<UInt_32>())), shape(shapeIn)
    {
        // a random turn per octave: two random directions, the second put across the first
        const auto along = normalize(
            Float3x8(randomNumbers(seeds, 1u), randomNumbers(seeds, 2u), randomNumbers(seeds, 3u))
        );
        const auto beside = Float3x8(randomNumbers(seeds, 4u), randomNumbers(seeds, 5u), randomNumbers(seeds, 6u));
        // (never along the first: the axis it leans on least, where the random one does)
        const auto across = cross(along, beside);
        const auto leaning = lengthSquared(across) < Float8(static_cast<Float>(1e-4));
        const auto upright = cross(along, Float3x8(along.soaY, along.soaZ, -along.soaX));
        const auto second = normalize(select(leaning, upright, across));
        const auto powers = frequencies();
        axesX = along * powers;
        axesY = second * powers;
        axesZ = cross(along, second) * powers;
        const auto shift = Float8(MostShift);
        origins = Float3x8(
            randomNumbers(seeds, 7u) * shift, randomNumbers(seeds, 8u) * shift, randomNumbers(seeds, 9u) * shift
        );

        // the octaves are nearly independent: their sum deviates by the root of the summed squared weights
        auto squares = Zero<Float>();
        auto weight = One<Float>();
        const auto count = clamp(octaves, One<ASizeT>(), MaxOctaves);
        weights = Zero<Float8>();
        for (auto octave = Zero<ASizeT>(); octave < count; ++octave)
        {
            weights[octave] = weight;
            squares += weight * weight;
            weight *= gain;
        }
        const auto each = shape == NoiseShape::Ridged ? GradientNoiseAbsoluteDeviation : GradientNoiseDeviation;
        weights *= Float8(Deviation / (each * vectorization::sqrt(squares)));
    }

    Float4 OctaveNoise::at(const Float4& point, const Float width) const noexcept
    {
        // (a branch: most hits of diffuse rays, whose cones are wide, need no noise; nor does a width that is no
        // number)
        if (!(width < VanishingWidth))
        {
            return Zero<Float4>();
        }
        const auto powers = frequencies();
        const auto shown = weights * shownShares(width, powers);

        const auto places = convert<Float3>(point);
        const auto noise = gradientNoise(
            Float3x8(
                dot(axesX, places) + origins.soaX, dot(axesY, places) + origins.soaY, dot(axesZ, places) + origins.soaZ
            ),
            seeds
        );

        // the octaves' slopes back in the point's space (a turned frame's transpose, times the frequency), and values
        auto values = noise.values;
        auto slopes = shown;
        // a branch: a root and a division that smooth noise doesn't need
        if (shape == NoiseShape::Ridged)
        {
            // rounded over the width, so that a ridge between two pixels doesn't flip the slope
            const auto rounding = max(Float8(width * GradientNoiseDeviation) * powers, Float8(RidgeRounding));
            const auto sides = sqrt(multiplyAdd(values, values, rounding * rounding));
            slopes = -shown * (values / sides);
            values = Float8(GradientNoiseMeanAbsolute) - sides;
        }
        const auto gradients = noise.gradients * slopes;
        const auto x = multiplyAdd(
            axesX.soaX, gradients.soaX, multiplyAdd(axesY.soaX, gradients.soaY, axesZ.soaX * gradients.soaZ)
        );
        const auto y = multiplyAdd(
            axesX.soaY, gradients.soaX, multiplyAdd(axesY.soaY, gradients.soaY, axesZ.soaY * gradients.soaZ)
        );
        const auto z = multiplyAdd(
            axesX.soaZ, gradients.soaX, multiplyAdd(axesY.soaZ, gradients.soaY, axesZ.soaZ * gradients.soaZ)
        );
        const auto w = values * shown;
        // the sums over the octaves, side by side
        const auto sums = transpose(Float4x4(
            lowerHalf(x) + upperHalf(x), lowerHalf(y) + upperHalf(y), lowerHalf(z) + upperHalf(z),
            lowerHalf(w) + upperHalf(w)
        ));
        return sums.soaX + sums.soaY + (sums.soaZ + sums.soaW);
    }
}
