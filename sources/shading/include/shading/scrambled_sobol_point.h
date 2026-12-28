#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // The point index of Sobol's sequence in [0, 1)^8, a dimension per lane, scrambled by the seed (Owen's nested
    // uniform scrambling by a hash, Laine and Karras 2011, its constants Burley's 2020): every 2^n points in a row from
    // a multiple of 2^n on lie one in each 2^n-th of every dimension, the first two dimensions' one in each of their
    // elementary rectangles, and two seeds have no pattern in common, which a shifted sequence's have. For samples of
    // more than two dimensions; sampling.h's sequences are cheaper. The same on every compiler, with 24 bits at any
    // index below 2^32
    [[nodiscard]] Float8 scrambledSobolPoint(UInt_32 seed, ASizeT index) noexcept;
}
