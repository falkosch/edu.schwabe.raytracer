#include "raytracing/shading/device/device_noise.h"
#include "../../../stdafx.h"

#include <shading/sampling.h>

namespace raytracer
{
    namespace
    {
        // Two sequences of numbers for one seed
        constexpr UInt_32 FirstNumbers = 0x6e6f6973;
        constexpr UInt_32 SecondNumbers = 0x67726169;

        // 8 numbers in [0, 1), evenly, by integer hashes
        [[nodiscard]] Float8 evenNumbers(const UInt_32 seed, const UInt_32 firstIndex) noexcept
        {
            constexpr auto Unit = static_cast<Float>(1.0 / 16777216);
            return convert<Float8>(shading::deriveSeeds(seed, firstIndex) >> 8u) * Float8(Unit);
        }
    }

    Float8 normalNumbers(const UInt_32 seed, const UInt_32 firstIndex) noexcept
    {
        // (Box and Muller)
        const auto lengths = One<Float8>() - evenNumbers(shading::deriveSeed(seed, FirstNumbers), firstIndex);
        const auto turns = evenNumbers(shading::deriveSeed(seed, SecondNumbers), firstIndex);
        Float8 sines, cosines;
        sincos(turns * (Two<Float8>() * Pi<Float8>()), sines, cosines);
        return sqrt(-Two<Float8>() * log(lengths)) * cosines;
    }

    Float8 photonCounts(const Float8& expected, const UInt_32 seed, const UInt_32 firstIndex) noexcept
    {
        constexpr auto PoissonLimit = static_cast<Float>(12);
        const auto few = expected < Float8(PoissonLimit);
        auto counts = Zero<Float8>();
        if (!allTrue(few))
        {
            // the skew too (Cornish and Fisher)
            const auto normal = normalNumbers(seed, firstIndex);
            const auto skewed = (normal * normal - One<Float8>()) / Float8(static_cast<Float>(6));
            counts = max(expected + sqrt(expected) * normal + skewed, Zero<Float8>());
        }
        if (anyTrue(few))
        {
            // the first number whose sum of the probabilities up to it is above an even one
            constexpr auto MostCount = 48;
            const auto number = evenNumbers(shading::deriveSeed(seed, FirstNumbers), firstIndex);
            const auto mean = select(few, expected, Zero<Float8>());
            auto probability = exp(-mean);
            auto sum = probability;
            auto whole = Zero<Float8>();
            for (auto count = 1; count <= MostCount; ++count)
            {
                const auto more = number >= sum;
                if (!anyTrue(more))
                {
                    break;
                }
                whole = select(more, Float8(static_cast<Float>(count)), whole);
                probability = probability * mean / Float8(static_cast<Float>(count));
                sum += probability;
            }
            counts = select(few, whole, counts);
        }
        return counts;
    }
}
