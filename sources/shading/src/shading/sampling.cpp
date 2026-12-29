#include "shading/sampling.h"
#include "../stdafx.h"

namespace shading
{
    namespace
    {
        // the golden ratio's fraction keeps consecutive values apart before hashing
        constexpr UInt_32 ValueSpread = 0x9e3779b9u;

        // the second offset component hashes the seed with these bits flipped
        constexpr UInt_32 OffsetYBits = 0x5bd1e995u;

        // Chris Wellons' lowbias32 integer hash, for a scalar (UInt_32) or for every lane of UInt4, UInt8_32: one
        // definition, so that the SIMD lanes hash exactly like the scalar
        template <typename V>
        [[nodiscard]] V hash(V x) noexcept
        {
            x ^= x >> 16u;
            x *= V(0x7feb352du);
            x ^= x >> 15u;
            x *= V(0x846ca68bu);
            x ^= x >> 16u;
            return x;
        }

        // Roberts' R2 sequence: 1 / g and 1 / g^2 for the plastic number g, the solution of x^3 = x + 1, in 0.32 fixed
        // point (0.7548776662 and 0.5698402910; both odd, so 2^32 indices take every value once). The integer sums
        // wrap around at 1 exactly, in the same order wherever they are computed, and keep 24 bits at any index: a
        // float sum keeps one bit less per doubling of the index (11 at the index 9000, a full render's)
        constexpr UInt_32 R2X = 0xc13fa9a9u;
        constexpr UInt_32 R2Y = 0x91e10da5u;

        // 2^-24: the upper 24 bits of a hash as a float in [0, 1)
        const Float UnitScale = One<Float>() / static_cast<Float>(1u << 24);
    }

    UInt_32 deriveSeed(const UInt_32 seed, const UInt_32 value) noexcept
    {
        return hash(seed ^ hash(value + ValueSpread));
    }

    UInt8_32 deriveSeeds(const UInt_32 seed, const UInt_32 firstValue) noexcept
    {
        const auto values = UInt8_32(firstValue) + UInt8_32(0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u);
        return deriveSeeds(UInt8_32(seed), values);
    }

    UInt8_32 deriveSeeds(const UInt8_32& seeds, const UInt8_32& values) noexcept
    {
        return hash(seeds ^ hash(values + UInt8_32(ValueSpread)));
    }

    UInt4_32 sequenceOffset2D(const UInt_32 seed) noexcept
    {
        // lowbias32 of 0 is 0: z and w stay 0
        return hash(UInt4_32(seed, seed ^ OffsetYBits, Zero<UInt_32>(), Zero<UInt_32>()));
    }

    Float4 sequencePoint2D(const UInt4_32& offset, const ASizeT index) noexcept
    {
        // the sums wrap around at 2^32 like the index; their upper 24 bits convert exactly, and scale exactly by a
        // power of two (z and w are 0)
        const auto steps = UInt4_32(R2X, R2Y, Zero<UInt_32>(), Zero<UInt_32>()) * UInt4_32(static_cast<UInt_32>(index));
        return convert<Float4>((offset + steps) >> 8u) * Float4(UnitScale);
    }

    void sequencePoints2D(const UInt4_32& offset, const ASizeT firstIndex, Float8& x, Float8& y) noexcept
    {
        const auto indices = UInt8_32(static_cast<UInt_32>(firstIndex)) + UInt8_32(0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u);
        const auto scale = Float8(UnitScale);
        x = convert<Float8>((UInt8_32(xxxx(offset)) + UInt8_32(R2X) * indices) >> 8u) * scale;
        y = convert<Float8>((UInt8_32(yyyy(offset)) + UInt8_32(R2Y) * indices) >> 8u) * scale;
    }

    Float8 sequencePoints1D(const UInt_32 seed, const ASizeT firstIndex) noexcept
    {
        // the golden ratio's fraction in 0.32 fixed point (odd), its sums as the 2D sequence's
        const auto indices = UInt8_32(static_cast<UInt_32>(firstIndex)) + UInt8_32(0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u);
        return convert<Float8>((UInt8_32(hash(seed ^ ValueSpread)) + UInt8_32(ValueSpread) * indices) >> 8u)
            * Float8(UnitScale);
    }

    Float4 sequencePoint2D(const UInt_32 seed, const ASizeT index) noexcept
    {
        return sequencePoint2D(sequenceOffset2D(seed), index);
    }

    ASizeT stratifiedIndex(const UInt_32 stratum, const ASizeT samples, const ASizeT sample) noexcept
    {
        return static_cast<ASizeT>(stratum) * samples + sample;
    }
}
