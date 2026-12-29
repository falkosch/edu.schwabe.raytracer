#include "raytracing/common/SeededRandom.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // 24 bits: as many as a float holds
        constexpr UInt_32 DroppedBits = 8;
        constexpr auto PerStep = static_cast<Float>(1.0 / 16777216.0);
    }

    SeededRandom::SeededRandom(const UInt_32 seed) noexcept : seed(seed), count() {}

    SeededRandom SeededRandom::part(const UInt_32 index) const noexcept
    {
        // (apart from the seeds of the numbers themselves)
        return SeededRandom(shading::deriveSeed(~seed, index));
    }

    Float SeededRandom::next() noexcept
    {
        return static_cast<Float>(shading::deriveSeed(seed, count++) >> DroppedBits) * PerStep;
    }

    Float SeededRandom::between(const Float_64 least, const Float_64 most) noexcept
    {
        return static_cast<Float>(least + (most - least) * next());
    }

    int SeededRandom::between(const int least, const int most) noexcept
    {
        return least + static_cast<int>(next() * static_cast<Float>(most - least + 1));
    }

    bool SeededRandom::chance(const Float_64 probability) noexcept
    {
        return next() < probability;
    }
}
