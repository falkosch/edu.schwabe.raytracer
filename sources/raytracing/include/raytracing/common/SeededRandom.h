#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The random numbers of what a seed generates (a city, a galaxy's clouds): integer hashes of the seed and a count,
    // scaled to floating point exactly, so that a seed gives the same with every compiler (the std library's
    // distributions don't)
    class SeededRandom
    {
    public:
        explicit SeededRandom(UInt_32 seed) noexcept;

        // Another sequence, that of a part of the whole: what is added to one part leaves the others as they are
        [[nodiscard]] SeededRandom part(UInt_32 index) const noexcept;

        // The next number: from 0 to below 1; from the least to below the most; from the least to the most
        [[nodiscard]] Float next() noexcept;
        [[nodiscard]] Float between(Float_64 least, Float_64 most) noexcept;
        [[nodiscard]] int between(int least, int most) noexcept;

        // Whether the next event of the probability happens
        [[nodiscard]] bool chance(Float_64 probability) noexcept;

    private:
        UInt_32 seed;
        UInt_32 count;
    };
}
