#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where 8 values of [0, 1) fall among the ascending starts of each lane's intervals (the lane's count of them,
    // at most maxCount, and one start more, the last 1; they begin at the lane's offset): the interval's index, by
    // bisection, the starts gathered by their indices (whole numbers below 2^24, which the lanes hold exactly)
    [[nodiscard]] Float8 intervalOf(
        const Float* starts, const Float8& offsets, const Float8& counts, ASizeT maxCount, const Float8& values
    ) noexcept;
}
