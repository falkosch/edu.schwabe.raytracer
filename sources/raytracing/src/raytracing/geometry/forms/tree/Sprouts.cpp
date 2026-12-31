#include "raytracing/geometry/forms/tree/Sprouts.h"
#include "../../../../stdafx.h"

#include <shading/sampling.h>

#include <algorithm>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The share of its branches that the shortest stem has (Weber and Penn 1995)
        constexpr auto LeastShare = 0.2;

        // The use of a sprout's random numbers for whether it is there
        constexpr UInt_32 ThereUse = 0x20u;
        constexpr UInt_32 DroppedBits = 8;
        constexpr auto PerStep = 1.0 / 16777216.0;
    }

    Sprouts::Sprouts(
        const TreeStems& on, const UInt_32 countIn, const Float bare, const ASizeT most, const Float share
    )
    {
        // (in double precision: a count of the parameters' has more digits than a float holds)
        const auto covered = [&](const ASizeT stem)
        {
            const auto from = std::max(static_cast<double>(bare), static_cast<double>(on.getStarts()[stem]));
            const auto part = bare < One<Float>() ? (1.0 - from) / (1.0 - static_cast<double>(bare)) : 0.0;
            const auto vigor = std::clamp(static_cast<double>(on.getVigors()[stem]), 0.0, 1.0);
            return static_cast<double>(countIn) * part * (LeastShare + (1.0 - LeastShare) * vigor);
        };
        auto wanted = 0.0;
        for (auto stem = Zero<ASizeT>(); stem < on.getCount(); ++stem)
        {
            wanted += std::floor(covered(stem) + 0.5);
        }
        limited = wanted > static_cast<double>(most);
        const auto fewer = limited ? static_cast<double>(most) / wanted : 1.0;
        const auto expected = static_cast<ASizeT>(wanted * fewer) + Float8::SIZE;
        stems.reserve(expected);
        numbers.reserve(expected);
        counts.reserve(expected);
        seeds.reserve(expected);
        for (auto stem = Zero<ASizeT>(); stem < on.getCount(); ++stem)
        {
            const auto here = static_cast<UInt_32>(
                limited ? covered(stem) * fewer : std::floor(covered(stem) + 0.5)
            );
            const auto stemSeed = ~on.getSeeds()[stem];
            for (auto number = Zero<UInt_32>(); number < here; ++number)
            {
                const auto seed = shading::deriveSeed(stemSeed, number);
                if (share < One<Float>()
                    && !(static_cast<double>(shading::deriveSeed(seed, ThereUse) >> DroppedBits) * PerStep
                        < static_cast<double>(share)))
                {
                    continue;
                }
                stems.push_back(static_cast<Int>(stem));
                numbers.push_back(static_cast<Float>(number));
                counts.push_back(static_cast<Float>(here));
                seeds.push_back(seed);
            }
        }
        count = stems.size();
        if (count > Zero<ASizeT>())
        {
            const auto padded = (count + Float8::SIZE - One<ASizeT>()) / Float8::SIZE * Float8::SIZE;
            stems.resize(padded, stems.back());
            numbers.resize(padded, numbers.back());
            counts.resize(padded, counts.back());
            seeds.resize(padded, seeds.back());
        }
    }

    ASizeT Sprouts::getCount() const noexcept
    {
        return count;
    }

    bool Sprouts::isLimited() const noexcept
    {
        return limited;
    }

    Int8 Sprouts::stemsAt(const ASizeT first) const noexcept
    {
        return Int8(stems.data() + first);
    }

    Float8 Sprouts::numbersAt(const ASizeT first) const noexcept
    {
        return Float8(numbers.data() + first);
    }

    Float8 Sprouts::countsAt(const ASizeT first) const noexcept
    {
        return Float8(counts.data() + first);
    }

    UInt8_32 Sprouts::seedsAt(const ASizeT first) const noexcept
    {
        return UInt8_32(
            seeds[first], seeds[first + 1], seeds[first + 2], seeds[first + 3], seeds[first + 4], seeds[first + 5],
            seeds[first + 6], seeds[first + 7]
        );
    }
}
