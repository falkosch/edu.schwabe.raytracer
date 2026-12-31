#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer::sky
{
    using namespace vectorization;

    // The noise of a cloud's billows: round bumps, packed close, with creases between them and smaller bumps on them
    // (three octaves of Worley's noise turned upside down, as Schneider and Vos 2015 take it), as a table for lookups 8
    // points at a time like WispNoise. The cube repeats after Period of the largest billows and lies askew
    class BillowNoise
    {
    public:
        // the cube's edge in the largest billows, and its texels
        static constexpr ASizeT Period = 4;
        static constexpr ASizeT Resolution = 64;

        // Another pattern per seed
        explicit BillowNoise(UInt_32 seed);

        // The noise at points in units of the largest billows, linear between the texels: from -1 to 1, 0 on average,
        // high inside the billows
        [[nodiscard]] Float8 at(const Float3x8& points) const noexcept;

    private:
        // the texels, x fastest, in blocks of 8
        std::vector<Float8, AlignedAllocator<Float8>> texels;
    };
}
