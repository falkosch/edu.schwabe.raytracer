#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Numbers of the normal distribution (mean 0, deviation 1), 8 for the seed from the index on
    [[nodiscard]] Float8 normalNumbers(UInt_32 seed, UInt_32 firstIndex) noexcept;

    // How many come where so many are expected (0 or more), each by itself: Poisson's distribution, 8 for the seed from
    // the index on. Whole numbers where few are expected, else as the normal distribution has them
    [[nodiscard]] Float8 photonCounts(const Float8& expected, UInt_32 seed, UInt_32 firstIndex) noexcept;
}
