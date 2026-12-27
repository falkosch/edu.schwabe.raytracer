#include "tests/CityRandom.h"
#include "../stdafx.h"

#include <shading.h>

namespace raytracerui
{
    namespace
    {
        // 24 bits: as many as a float holds
        constexpr UInt_32 DroppedBits = 8;
        constexpr auto PerStep = static_cast<Float>(1.0 / 16777216.0);
    }

    CityRandom::CityRandom(const UInt_32 seed) noexcept : seed(seed), count() {}

    CityRandom CityRandom::part(const UInt_32 index) const noexcept
    {
        // (apart from the seeds of the numbers themselves)
        return CityRandom(shading::deriveSeed(~seed, index));
    }

    Float CityRandom::next() noexcept
    {
        return static_cast<Float>(shading::deriveSeed(seed, count++) >> DroppedBits) * PerStep;
    }

    Float CityRandom::between(const Float_64 least, const Float_64 most) noexcept
    {
        return static_cast<Float>(least + (most - least) * next());
    }

    int CityRandom::between(const int least, const int most) noexcept
    {
        return least + static_cast<int>(next() * static_cast<Float>(most - least + 1));
    }

    bool CityRandom::chance(const Float_64 probability) noexcept
    {
        return next() < probability;
    }
}
