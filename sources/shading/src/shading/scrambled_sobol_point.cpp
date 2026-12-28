#include "shading/scrambled_sobol_point.h"
#include "../stdafx.h"

#include "shading/sampling.h"

#include <array>
#include <bit>

namespace shading
{
    namespace
    {
        constexpr ASizeT Dimensions = 8;
        constexpr ASizeT Bits = 32;

        // A dimension's primitive polynomial over GF(2), its degree and its inner coefficients, and its first direction
        // numbers (Joe and Kuo 2008, new-joe-kuo-6.21201)
        struct Dimension
        {
            UInt_32 degree;
            UInt_32 coefficients;
            std::array<UInt_32, 5> first;
        };
        constexpr std::array<Dimension, Dimensions - 1> Polynomials{{
            {1, 0, {1}},
            {2, 1, {1, 3}},
            {3, 1, {1, 3, 1}},
            {3, 2, {1, 1, 1}},
            {4, 1, {1, 1, 3, 3}},
            {4, 4, {1, 3, 5, 13}},
            {5, 2, {1, 1, 5, 5, 17}},
        }};

        // What each bit of the index adds to the dimensions' numbers, a dimension per lane, in 0.32 fixed point
        struct Directions
        {
            alignas(YMM_ALIGNMENT) std::array<std::array<UInt_32, Dimensions>, Bits> ofBit{};
        };

        constexpr Directions SobolDirections = []
        {
            Directions directions{};
            for (ASizeT bit = 0; bit < Bits; ++bit)
            {
                // the first dimension is van der Corput's sequence
                directions.ofBit[bit][0] = 0x80000000u >> bit;
            }
            for (ASizeT i = 0; i < Polynomials.size(); ++i)
            {
                const auto& [degree, coefficients, first] = Polynomials[i];
                const auto lane = i + 1;
                for (ASizeT bit = 0; bit < Bits; ++bit)
                {
                    if (bit < degree)
                    {
                        directions.ofBit[bit][lane] = first[bit] << (Bits - 1 - bit);
                        continue;
                    }
                    const auto before = directions.ofBit[bit - degree][lane];
                    auto number = before ^ (before >> degree);
                    for (UInt_32 k = 1; k < degree; ++k)
                    {
                        if ((coefficients >> (degree - 1 - k)) & 1u)
                        {
                            number ^= directions.ofBit[bit - k][lane];
                        }
                    }
                    directions.ofBit[bit][lane] = number;
                }
            }
            return directions;
        }();

        // The bits of each lane in the opposite order
        [[nodiscard]] UInt8_32 reverseBits(UInt8_32 v) noexcept
        {
            v = (v >> 16u) | (v << 16u);
            v = ((v & UInt8_32(0x00ff00ffu)) << 8u) | ((v >> 8u) & UInt8_32(0x00ff00ffu));
            v = ((v & UInt8_32(0x0f0f0f0fu)) << 4u) | ((v >> 4u) & UInt8_32(0x0f0f0f0fu));
            v = ((v & UInt8_32(0x33333333u)) << 2u) | ((v >> 2u) & UInt8_32(0x33333333u));
            return ((v & UInt8_32(0x55555555u)) << 1u) | ((v >> 1u) & UInt8_32(0x55555555u));
        }

        // 2^-24: the upper 24 bits as a number in [0, 1)
        const Float UnitScale = One<Float>() / static_cast<Float>(1u << 24);
    }

    Float8 scrambledSobolPoint(const UInt_32 seed, const ASizeT index) noexcept
    {
        auto numbers = Zero<UInt8_32>();
        for (auto rest = static_cast<UInt_32>(index); rest != Zero<UInt_32>(); rest &= rest - One<UInt_32>())
        {
            numbers ^= UInt8_32(SobolDirections.ofBit[static_cast<ASizeT>(std::countr_zero(rest))].data());
        }
        // In the opposite order of the bits, each step changes a bit by those below it alone: by the ones above it
        // again in the right order, which swaps the halves of every interval at every size
        const auto seeds = deriveSeeds(seed, Zero<UInt_32>());
        auto scrambled = reverseBits(numbers);
        scrambled ^= scrambled * UInt8_32(0x3d20adeau);
        scrambled += seeds;
        scrambled *= (seeds >> 16u) | One<UInt8_32>();
        scrambled ^= scrambled * UInt8_32(0x05526c56u);
        scrambled ^= scrambled * UInt8_32(0x53a22864u);
        return convert<Float8>(reverseBits(scrambled) >> 8u) * Float8(UnitScale);
    }
}
