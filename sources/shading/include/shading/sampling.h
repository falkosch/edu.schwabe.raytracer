#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // A new seed from a seed and a value, e.g. a pixel index or the number of a sample: integer hashing only, so the
    // same on every compiler
    [[nodiscard]] UInt_32 deriveSeed(UInt_32 seed, UInt_32 value) noexcept;

    // deriveSeed(seed, firstValue + i) in lane i, for the 8 values from firstValue on: the same hash in SIMD lanes
    UInt8_32 deriveSeeds(UInt_32 seed, UInt_32 firstValue) noexcept;

    // deriveSeed(seeds[i], values[i]) in lane i
    UInt8_32 deriveSeeds(const UInt8_32& seeds, const UInt8_32& values) noexcept;

    // The point index of a low-discrepancy sequence in [0, 1)^2 (x, y; Roberts' R2), shifted by the seed
    // (Cranley-Patterson rotation): the first n points spread evenly for any n, and every seed gives its own pattern.
    // The sums are integers in 0.32 fixed point: the points are the same in the SIMD lanes and on every compiler, with
    // 24 bits at any index (the index wraps around at 2^32). sequencePoint2D(seed, 0) is a uniform value per seed.
    Float4 sequencePoint2D(UInt_32 seed, ASizeT index) noexcept;

    // The shift of the seed's sequence in 0.32 fixed point (x, y; z and w are 0), both components hashed in SIMD lanes
    // at once: loops over the points of one seed compute it once and pass it to sequencePoint2D(offset, index)
    UInt4_32 sequenceOffset2D(UInt_32 seed) noexcept;

    // The point index of the sequence with that shift: sequencePoint2D(sequenceOffset2D(seed), index) is
    // sequencePoint2D(seed, index)
    Float4 sequencePoint2D(const UInt4_32& offset, ASizeT index) noexcept;

    // The points firstIndex to firstIndex + 7 of the sequence with that shift, one per lane (x and y apart): the
    // samples of a hit 8 at a time, lane i exactly sequencePoint2D(offset, firstIndex + i)
    void sequencePoints2D(const UInt4_32& offset, ASizeT firstIndex, Float8& x, Float8& y) noexcept;

    // The points firstIndex to firstIndex + 7 of a low-discrepancy sequence in [0, 1) (the golden ratio's), shifted by
    // the seed, one per lane: a third variable beside a 2D sequence's points of the same indices, independent of
    // both (two 2D sequences of different seeds are each other's shifted)
    Float8 sequencePoints1D(UInt_32 seed, ASizeT firstIndex) noexcept;

    // The sequence index of a ray's sample when the rays of several strata (the sub-samples of a pixel) share one
    // sequence: stratum s takes the points s * samples to (s + 1) * samples - 1. samples must be the number of
    // samples the hit takes, not their maximum: a fixed stride would spread few samples per hit along a line.
    [[nodiscard]] ASizeT stratifiedIndex(UInt_32 stratum, ASizeT samples, ASizeT sample) noexcept;
}
