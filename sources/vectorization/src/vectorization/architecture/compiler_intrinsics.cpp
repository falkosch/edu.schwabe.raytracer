#include "vectorization/architecture/compiler_intrinsics.h"

#ifndef ARCH_X64
#include <array>
#endif

#include <cstring>

namespace vectorization {
  PackedInts_128 _mm_load_si128(const UInt_32 *const values) noexcept {
    PackedInts_128 target;
    std::memcpy(&target, values, sizeof target);
    return target;
  }

  PackedFloat4_128 _mm_cvtepu32_ps(const PackedInts_128 &values) noexcept {
    // Generate sign bit mask (0x80000000) without literals: all-ones shifted left by 31.
    const auto allOnes = _mm_cmpeq_epi32(_mm_setzero_si128(), _mm_setzero_si128());
    const auto highBit = _mm_slli_epi32(allOnes, 31);
    // Clear the high bit so the lower 31 bits fit in signed int32 range for exact conversion.
    const auto low31 = _mm_andnot_si128(highBit, values);
    // Derive 2^31 as float: convert signed 0x80000000 (-2147483648) then strip sign bit.
    const auto highBitFloat = _mm_andnot_ps(_mm_castsi128_ps(highBit), _mm_cvtepi32_ps(highBit));
    // Build a mask for elements that had the high bit set.
    const auto hadHighBit = _mm_castsi128_ps(_mm_cmpeq_epi32(_mm_and_si128(values, highBit), highBit));
    // Convert lower 31 bits and conditionally add 2^31 for elements that had it set.
    return _mm_add_ps(_mm_cvtepi32_ps(low31), _mm_and_ps(hadHighBit, highBitFloat));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 _mm256_cvtepu32_ps(const PackedInts_256 &values) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    // the steps of _mm_cvtepu32_ps in 256 bits, so that every lane rounds the same
    const auto allOnes = _mm256_cmpeq_epi32(_mm256_setzero_si256(), _mm256_setzero_si256());
    const auto highBit = _mm256_slli_epi32(allOnes, 31);
    const auto low31 = _mm256_andnot_si256(highBit, values);
    const auto highBitFloat = _mm256_andnot_ps(_mm256_castsi256_ps(highBit), _mm256_cvtepi32_ps(highBit));
    const auto hadHighBit = _mm256_castsi256_ps(_mm256_cmpeq_epi32(_mm256_and_si256(values, highBit), highBit));
    return _mm256_add_ps(_mm256_cvtepi32_ps(low31), _mm256_and_ps(hadHighBit, highBitFloat));
#else
    // AVX has no 256-bit integer operations: by halves
    const auto lo = vectorization::_mm_cvtepu32_ps(_mm256_castsi256_si128(values));
    const auto hi = vectorization::_mm_cvtepu32_ps(_mm256_extractf128_si256(values, 1));
    return joinHalves(lo, hi);
#endif
  }

  PackedFloat4_256 joinHalves(const PackedFloat2_128 &lower, const PackedFloat2_128 &upper) noexcept {
#if defined(_MSC_VER) && !defined(__clang__)
    // upper into both halves, then the lower half from lower. _mm256_permute2f128_pd goes wrong too, of the two halves
    // and of upper with itself, so AVX takes upper from memory.
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto upperTwice = _mm256_permute4x64_pd(_mm256_castpd128_pd256(upper), 0b01000100);
#else
    const auto upperTwice = _mm256_broadcast_pd(&upper);
#endif
    return _mm256_blend_pd(_mm256_castpd128_pd256(lower), upperTwice, 0b1100);
#else
    return _mm256_set_m128d(upper, lower);
#endif
  }

  PackedFloat8_256 joinHalves(const PackedFloat4_128 &lower, const PackedFloat4_128 &upper) noexcept {
#if defined(_MSC_VER) && !defined(__clang__)
    return _mm256_castpd_ps(joinHalves(_mm_castps_pd(lower), _mm_castps_pd(upper)));
#else
    return _mm256_set_m128(upper, lower);
#endif
  }

  PackedInts_256 joinHalves(const PackedInts_128 &lower, const PackedInts_128 &upper) noexcept {
#if defined(_MSC_VER) && !defined(__clang__) && VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto upperTwice = _mm256_permute4x64_epi64(_mm256_castsi128_si256(upper), 0b01000100);
    return _mm256_blend_epi32(_mm256_castsi128_si256(lower), upperTwice, 0b11110000);
#elif defined(_MSC_VER) && !defined(__clang__)
    return _mm256_castpd_si256(joinHalves(_mm_castsi128_pd(lower), _mm_castsi128_pd(upper)));
#else
    return _mm256_set_m128i(upper, lower);
#endif
  }
#endif

  Int_64 _mm_popcnt_u64(const UInt_64 value) noexcept {
    // see https://stackoverflow.com/a/17355341
#ifdef ARCH_X64
    return ::_mm_popcnt_u64(value);
#else
    const auto count =
        _mm_popcnt_u32(static_cast<UInt_32>(value & 0xffffffff)) + _mm_popcnt_u32(static_cast<UInt_32>(value >> 32));
    return Int_64{count};
#endif
  }

  namespace {
    [[nodiscard]] UInt_64 x_64(const PackedInts_128 &values) noexcept {
#ifdef ARCH_X64
      return static_cast<UInt_64>(_mm_cvtsi128_si64(values));
#else
      std::array<UInt_64, 2> bits;
      std::memcpy(bits.data(), &values, sizeof values);
      return bits.front();
#endif
    }
  }

  Int_64 _mm_popcnt_si128(const PackedInts_128 &values) noexcept {
    // see https://stackoverflow.com/a/17355341
    return _mm_popcnt_u64(x_64(values)) + _mm_popcnt_u64(x_64(_mm_unpackhi_epi64(values, values)));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  Int_64 _mm256_popcnt_si256(const PackedInts_256 &values) noexcept {
    return _mm_popcnt_si128(_mm256_castsi256_si128(values)) + _mm_popcnt_si128(_mm256_extractf128_si256(values, 1));
  }
#endif

  Int_64 _mm_popcnt_pd(const PackedFloat2_128 &values) noexcept {
    return _mm_popcnt_si128(_mm_castpd_si128(values));
  }

  Int_64 _mm_popcnt_ps(const PackedFloat4_128 &values) noexcept {
    return _mm_popcnt_si128(_mm_castps_si128(values));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  Int_64 _mm256_popcnt_ps(const PackedFloat8_256 &values) noexcept {
    return _mm256_popcnt_si256(_mm256_castps_si256(values));
  }

  Int_64 _mm256_popcnt_pd(const PackedFloat4_256 &values) noexcept {
    return _mm256_popcnt_si256(_mm256_castpd_si256(values));
  }
#endif
}
