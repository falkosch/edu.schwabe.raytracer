#pragma once

#include "vectorization/architecture.h"

#include <array>
#include <bit>
#include <limits>
#include <type_traits>

// How the constant functions (One, OneX, MaskXY, Pi, ...) make their vectors: by instructions only, after Agner Fog,
// "Optimizing subroutines in assembly language", section "Generating constants": all bits set, then shifted (1, 0.5, 2,
// infinity, masks, ...), other values (pi, ...) as an immediate operand that is broadcast, 0 as a register XORed with
// itself.
//
// The compilers evaluate intrinsics of constants and turn the instructions into loads from memory. The notes below say
// what keeps them from it; check the machine code after changes.

namespace vectorization {
  namespace packed_constant {
    template <typename T>
    [[nodiscard]] consteval auto bitsOf(const T value) noexcept {
      if constexpr (sizeof(T) == sizeof(UInt_64)) {
        return std::bit_cast<UInt_64>(value);
      } else if constexpr (sizeof(T) == sizeof(UInt_32)) {
        return std::bit_cast<UInt_32>(value);
      } else if constexpr (sizeof(T) == sizeof(UInt_16)) {
        return std::bit_cast<UInt_16>(value);
      } else {
        return std::bit_cast<UInt_8>(value);
      }
    }

    template <typename Bits>
    inline constexpr int Width = std::numeric_limits<Bits>::digits;

    // Bit i: whether lane i of a register of LaneCount lanes holds the value. No flags: all do; four flags for eight
    // lanes: the same in both halves.
    template <int LaneCount, bool... Lanes>
    [[nodiscard]] consteval unsigned laneMaskOf() noexcept {
      if constexpr (sizeof...(Lanes) == 0) {
        return ~0u >> (32 - LaneCount);
      } else {
        constexpr auto FlagCount = static_cast<int>(sizeof...(Lanes));
        static_assert(FlagCount == LaneCount || 2 * FlagCount == LaneCount);
        constexpr std::array<bool, sizeof...(Lanes)> Flags{Lanes...};
        unsigned mask = 0;
        for (int i = 0; i < LaneCount; ++i) {
          mask |= (Flags[i % FlagCount] ? 1u : 0u) << i;
        }
        return mask;
      }
    }

    // A 32-bit word whose lanes all hold the bits
    template <auto Bits>
    [[nodiscard]] consteval Int_32 wordOf() noexcept {
      UInt_32 word = 0;
      for (int bit = 0; bit < 32; bit += Width<decltype(Bits)>) {
        word |= static_cast<UInt_32>(Bits) << bit;
      }
      return static_cast<Int_32>(word);
    }

    // clang and GCC evaluate the steps of a constant as far as they can see its value: hide it after each step. MSVC has
    // no such means, but evaluates bit shifts only of what it has compared or set by 32-bit lanes (see allBits128).
    template <typename T>
    [[nodiscard]] T hideValue(T value) noexcept {
#if defined(__clang__) || defined(__GNUC__)
      if constexpr (std::is_integral_v<T>) {
        __asm__("" : "+r"(value));
      } else {
        __asm__("" : "+x"(value));
      }
#endif
      return value;
    }

    // MSVC takes all bits set from memory where they are an operand themselves, but not the result of an arithmetic
    // shift, which leaves them as they are.
#if defined(_MSC_VER) && !defined(__clang__)
    inline constexpr bool AllBitsNeedAShift = true;
#else
    inline constexpr bool AllBitsNeedAShift = false;
#endif

    // Whether the bits are one run of ones that shifts make from all bits set (there are none for 8-bit lanes)
    template <auto Bits>
    inline constexpr bool IsShiftedOnes =
        std::popcount(Bits) + std::countl_zero(Bits) + std::countr_zero(Bits) == Width<decltype(Bits)> &&
        (Width<decltype(Bits)> > 8 || std::popcount(Bits) == Width<decltype(Bits)>);

    // all bits set -> ones shifted left, then right
    template <auto Bits>
    inline constexpr int RightShift = std::countl_zero(Bits);

    template <auto Bits>
    inline constexpr int LeftShift = std::countl_zero(Bits) + std::countr_zero(Bits);

    template <auto Bits>
    inline constexpr bool IsAllOnes = LeftShift<Bits> == 0 && RightShift<Bits> == 0;

    [[nodiscard]] inline PackedInts_128 allBits128() noexcept {
      return hideValue(_mm_set1_epi64x(-1));
    }

    template <auto Bits>
    [[nodiscard]] PackedInts_128 broadcast128() noexcept {
      if constexpr (Width<decltype(Bits)> == 64) {
        return _mm_shuffle_epi32(_mm_cvtsi64_si128(hideValue(static_cast<Int_64>(Bits))), 0b01000100);
      } else {
        constexpr auto Word = wordOf<Bits>();
        return _mm_shuffle_epi32(_mm_cvtsi32_si128(hideValue(Word)), 0);
      }
    }

    // Byte shifts leave the value only in the lanes of the mask, neighbours all
    template <int LaneCount, unsigned LaneMask>
    [[nodiscard]] PackedInts_128 keepLanes128(PackedInts_128 v) noexcept {
      constexpr int LaneSize = 16 / LaneCount;
      constexpr int First = std::countr_zero(LaneMask);
      constexpr int Count = std::popcount(LaneMask);
      static_assert(LaneMask >> First == (1u << Count) - 1, "the lanes must be neighbours");
      constexpr bool ReachesTheLast = First + Count == LaneCount;
      if constexpr (!ReachesTheLast) {
        v = hideValue(_mm_srli_si128(v, (LaneCount - Count) * LaneSize));
      }
      if constexpr (First > 0) {
        v = hideValue(_mm_slli_si128(v, First * LaneSize));
      }
      return v;
    }

    template <auto Bits>
    [[nodiscard]] PackedInts_128 shiftBits128(PackedInts_128 v) noexcept {
      constexpr int LaneWidth = Width<decltype(Bits)>;
      if constexpr (LeftShift<Bits> > 0 && std::countr_zero(Bits) > 0) {
        if constexpr (LaneWidth == 64) {
          v = hideValue(_mm_slli_epi64(v, LeftShift<Bits>));
        } else if constexpr (LaneWidth == 32) {
          v = hideValue(_mm_slli_epi32(v, LeftShift<Bits>));
        } else {
          v = hideValue(_mm_slli_epi16(v, LeftShift<Bits>));
        }
      }
      if constexpr (RightShift<Bits> > 0) {
        if constexpr (LaneWidth == 64) {
          v = hideValue(_mm_srli_epi64(v, RightShift<Bits>));
        } else if constexpr (LaneWidth == 32) {
          v = hideValue(_mm_srli_epi32(v, RightShift<Bits>));
        } else {
          v = hideValue(_mm_srli_epi16(v, RightShift<Bits>));
        }
      }
      return v;
    }

    template <auto Bits, unsigned LaneMask>
    [[nodiscard]] PackedInts_128 make128() noexcept {
      constexpr int LaneCount = 128 / Width<decltype(Bits)>;
      constexpr bool InAllLanes = LaneMask == laneMaskOf<LaneCount>();
      if constexpr (LaneMask == 0) {
        return _mm_setzero_si128();
      } else if constexpr (!IsShiftedOnes<Bits>) {
        const auto v = broadcast128<Bits>();
        if constexpr (InAllLanes) {
          return v;
        } else {
          return keepLanes128<LaneCount, LaneMask>(v);
        }
      } else if constexpr (!InAllLanes) {
        // the byte shifts first: MSVC doesn't evaluate them, nor what follows
        return shiftBits128<Bits>(keepLanes128<LaneCount, LaneMask>(allBits128()));
      } else if constexpr (IsAllOnes<Bits> && AllBitsNeedAShift) {
        return _mm_srai_epi32(allBits128(), 31);
      } else {
        return shiftBits128<Bits>(allBits128());
      }
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    [[nodiscard]] inline PackedInts_256 allBits256() noexcept {
      return hideValue(_mm256_set1_epi64x(-1));
    }

    template <auto Bits>
    [[nodiscard]] PackedInts_256 broadcast256() noexcept {
      if constexpr (Width<decltype(Bits)> == 64) {
        return _mm256_broadcastq_epi64(_mm_cvtsi64_si128(hideValue(static_cast<Int_64>(Bits))));
      } else {
        constexpr auto Word = wordOf<Bits>();
        return _mm256_broadcastd_epi32(_mm_cvtsi32_si128(hideValue(Word)));
      }
    }

    template <auto Bits>
    [[nodiscard]] PackedInts_256 shiftBits256(PackedInts_256 v) noexcept {
      constexpr int LaneWidth = Width<decltype(Bits)>;
      if constexpr (LeftShift<Bits> > 0 && std::countr_zero(Bits) > 0) {
        if constexpr (LaneWidth == 64) {
          v = hideValue(_mm256_slli_epi64(v, LeftShift<Bits>));
        } else if constexpr (LaneWidth == 32) {
          v = hideValue(_mm256_slli_epi32(v, LeftShift<Bits>));
        } else {
          v = hideValue(_mm256_slli_epi16(v, LeftShift<Bits>));
        }
      }
      if constexpr (RightShift<Bits> > 0) {
        if constexpr (LaneWidth == 64) {
          v = hideValue(_mm256_srli_epi64(v, RightShift<Bits>));
        } else if constexpr (LaneWidth == 32) {
          v = hideValue(_mm256_srli_epi32(v, RightShift<Bits>));
        } else {
          v = hideValue(_mm256_srli_epi16(v, RightShift<Bits>));
        }
      }
      return v;
    }

    template <auto Bits>
    [[nodiscard]] PackedInts_256 makeInAllLanes256() noexcept {
      if constexpr (!IsShiftedOnes<Bits>) {
        return broadcast256<Bits>();
      } else if constexpr (IsAllOnes<Bits> && AllBitsNeedAShift) {
        return _mm256_srai_epi32(allBits256(), 31);
      } else {
        return shiftBits256<Bits>(allBits256());
      }
    }

    // Bit i: whether the 32-bit word i belongs to a lane of the mask
    template <int LaneWidth, unsigned LaneMask>
    [[nodiscard]] consteval int selectedWordsOf() noexcept {
      int selected = 0;
      for (int i = 0; i < 8; ++i) {
        selected |= static_cast<int>(LaneMask >> (32 * i / LaneWidth) & 1u) << i;
      }
      return selected;
    }

    template <auto Bits, unsigned LaneMask>
    [[nodiscard]] PackedInts_256 make256() noexcept {
      constexpr int LaneCount = 256 / Width<decltype(Bits)>;
      if constexpr (LaneMask == laneMaskOf<LaneCount>()) {
        return makeInAllLanes256<Bits>();
      } else if constexpr (Width<decltype(Bits)> < 32) {
        // (the blend below takes whole 32-bit words: lanes of 8 and 16 bits by their halves' byte shifts)
        constexpr int HalfLaneCount = LaneCount / 2;
        constexpr auto HalfMask = laneMaskOf<HalfLaneCount>();
        return joinHalves(make128<Bits, LaneMask & HalfMask>(), make128<Bits, (LaneMask >> HalfLaneCount)>());
      } else {
        return _mm256_blend_epi32(
            _mm256_setzero_si256(), makeInAllLanes256<Bits>(), (selectedWordsOf<Width<decltype(Bits)>, LaneMask>())
        );
      }
    }
#elif VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    template <auto Bits, unsigned LaneMask>
    [[nodiscard]] PackedInts_256 make256() noexcept {
      constexpr int HalfLaneCount = 128 / Width<decltype(Bits)>;
      constexpr auto HalfMask = laneMaskOf<HalfLaneCount>();
      return joinHalves(make128<Bits, LaneMask & HalfMask>(), make128<Bits, (LaneMask >> HalfLaneCount)>());
    }
#endif
  }

  // Value in the lanes whose flag is set, 0 in the others; without flags in every lane. A lane is as wide as Value,
  // whose bits go into the lanes as they are. Four flags for eight lanes hold for both halves.
  template <typename PackedType, auto Value, bool... Lanes>
  [[nodiscard]] PackedType packedConstant() noexcept {
    constexpr auto Bits = packed_constant::bitsOf(Value);
    constexpr auto LaneMask = packed_constant::laneMaskOf<static_cast<int>(sizeof(PackedType) / sizeof(Value)), Lanes...>();
    if constexpr (std::is_same_v<PackedType, PackedFloat4_128>) {
      return _mm_castsi128_ps(packed_constant::make128<Bits, LaneMask>());
    } else if constexpr (std::is_same_v<PackedType, PackedFloat2_128>) {
      return _mm_castsi128_pd(packed_constant::make128<Bits, LaneMask>());
    } else if constexpr (std::is_same_v<PackedType, PackedInts_128>) {
      return packed_constant::make128<Bits, LaneMask>();
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    } else if constexpr (std::is_same_v<PackedType, PackedFloat8_256>) {
      return _mm256_castsi256_ps(packed_constant::make256<Bits, LaneMask>());
    } else if constexpr (std::is_same_v<PackedType, PackedFloat4_256>) {
      return _mm256_castsi256_pd(packed_constant::make256<Bits, LaneMask>());
    } else {
      static_assert(std::is_same_v<PackedType, PackedInts_256>);
      return packed_constant::make256<Bits, LaneMask>();
#endif
    }
  }
}
