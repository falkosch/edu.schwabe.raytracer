#pragma once

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The noise that makes wisps in a fog (FogVolume::wisps), as a table for lookups 8 points at a time: every shadow
    // ray through the fog takes 8 points, and the noise generators of the materials, a point at a time, took twice the
    // rest of a render together. Three octaves of random values on lattices of 1, 1/2 and 1/4 of a wisp, smoothed by
    // cubic B-splines, Resolution texels along a cube of Period wisps, which repeats; the cube lies askew in the world,
    // so that no wall or floor shows the repetition in rows.
    class WispNoise
    {
    public:
        // the cube's edge in wisps of the largest size, and its texels
        static constexpr ASizeT Period = 8;
        static constexpr ASizeT Resolution = 64;

        // Another pattern per seed; about half a millisecond
        explicit WispNoise(UInt_32 seed);

        // The noise at points in units of the largest wisps' size, linear between the texels: from -1 to 1, 0 on
        // average
        [[nodiscard]] Float8 at(const Float3x8& points) const noexcept;

    private:
        // the texels, x fastest, in blocks of 8
        std::vector<Float8, AlignedAllocator<Float8>> texels;
    };
}
