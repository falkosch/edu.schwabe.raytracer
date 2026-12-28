#pragma once

#include "vectorization/architecture.h"
#include "vectorization/blends/blend_256i.h"

#include "swizzle_128i.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  [[nodiscard]] PackedInts_256 swizzle(const PackedInts_256 &values) noexcept {
    static_assert(X < VectorSizes::W, "Index X is out of range");
    static_assert(Y < VectorSizes::W, "Index Y is out of range");
    static_assert(Z < VectorSizes::W, "Index Z is out of range");
    static_assert(W < VectorSizes::W, "Index W is out of range");

    constexpr auto PermuteMask = X | (Y << 2) | (Z << 4) | (W << 6);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_shuffle_epi32(values, PermuteMask);
#else
    return _mm256_castps_si256(_mm256_permute_ps(_mm256_castsi256_ps(values), PermuteMask));
#endif
  }

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z, VectorIndices::W>(const PackedInts_256 &values
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Y, VectorIndices::Y>(const PackedInts_256 &values
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::W, VectorIndices::W>(const PackedInts_256 &values
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(const PackedInts_256 &values
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(const PackedInts_256 &values
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  swizzle<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(const PackedInts_256 &values
  ) noexcept;

  [[nodiscard]] PackedInts_256 xxxx(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 yyyy(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 zzzz(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 wwww(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 xxyy(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 xyxy(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 yyww(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 zzww(const PackedInts_256 &values) noexcept;
  [[nodiscard]] PackedInts_256 zwzw(const PackedInts_256 &values) noexcept;

  template <ASizeT X1, ASizeT X2, ASizeT X3, ASizeT X4, ASizeT X5, ASizeT X6, ASizeT X7, ASizeT X8>
  [[nodiscard]] PackedInts_256 swizzle(const PackedInts_256 &values) noexcept {
    static_assert(X1 < VectorSizes::X8, "Index X1 is out of range");
    static_assert(X2 < VectorSizes::X8, "Index X2 is out of range");
    static_assert(X3 < VectorSizes::X8, "Index X3 is out of range");
    static_assert(X4 < VectorSizes::X8, "Index X4 is out of range");
    static_assert(X5 < VectorSizes::X8, "Index X5 is out of range");
    static_assert(X6 < VectorSizes::X8, "Index X6 is out of range");
    static_assert(X7 < VectorSizes::X8, "Index X7 is out of range");
    static_assert(X8 < VectorSizes::X8, "Index X8 is out of range");

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_permutevar8x32_epi32(values, _mm256_setr_epi32(X1, X2, X3, X4, X5, X6, X7, X8));
#else
    const auto swizzledX1toX4 =
        swizzle<X1 & VectorIndices::X4, X2 & VectorIndices::X4, X3 & VectorIndices::X4, X4 & VectorIndices::X4>(values);

    const auto swizzledX5toX8 =
        swizzle<X5 & VectorIndices::X4, X6 & VectorIndices::X4, X7 & VectorIndices::X4, X8 & VectorIndices::X4>(values);

    const auto swizzledLo =
        joinHalves(_mm256_castsi256_si128(swizzledX1toX4), _mm256_castsi256_si128(swizzledX5toX8));
    const auto swizzledHi =
        joinHalves(_mm256_extractf128_si256(swizzledX1toX4, 1), _mm256_extractf128_si256(swizzledX5toX8, 1));

    return blend<
        X1 >= VectorIndices::X5, X2 >= VectorIndices::X5, X3 >= VectorIndices::X5, X4 >= VectorIndices::X5,
        X5 >= VectorIndices::X5, X6 >= VectorIndices::X5, X7 >= VectorIndices::X5, X8 >= VectorIndices::X5>(
        swizzledLo, swizzledHi
    );
#endif
  }

  template <>
  [[nodiscard]] PackedInts_256 swizzle<
      VectorIndices::X1, VectorIndices::X2, VectorIndices::X3, VectorIndices::X4, VectorIndices::X5, VectorIndices::X6,
      VectorIndices::X7, VectorIndices::X8>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] PackedInts_256 swizzle<
      VectorIndices::X5, VectorIndices::X6, VectorIndices::X7, VectorIndices::X8, VectorIndices::X1, VectorIndices::X2,
      VectorIndices::X3, VectorIndices::X4>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] PackedInts_256 swizzle<
      VectorIndices::X1, VectorIndices::X2, VectorIndices::X3, VectorIndices::X4, VectorIndices::X1, VectorIndices::X2,
      VectorIndices::X3, VectorIndices::X4>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] PackedInts_256 swizzle<
      VectorIndices::X5, VectorIndices::X6, VectorIndices::X7, VectorIndices::X8, VectorIndices::X5, VectorIndices::X6,
      VectorIndices::X7, VectorIndices::X8>(const PackedInts_256 &values) noexcept;

  // Swizzles the 16-bit lanes of both 128-bit halves by the same indices (0 to 7, within the half)
  template <ASizeT... Indices>
  [[nodiscard]] PackedInts_256 swizzle16(const PackedInts_256 &values) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    static_assert(sizeof...(Indices) == VectorSizes::X8, "One index per lane of a half");
    static_assert(((Indices < VectorSizes::X8) && ...), "Index is out of range");
    const auto byteIndices = _mm_setr_epi16(static_cast<short>(Indices * 2 | (Indices * 2 + 1) << 8)...);
    return _mm256_shuffle_epi8(values, _mm256_broadcastsi128_si256(byteIndices));
#else
    return joinHalves(
        swizzle16<Indices...>(_mm256_castsi256_si128(values)),
        swizzle16<Indices...>(_mm256_extractf128_si256(values, 1))
    );
#endif
  }

  // Swizzles the 8-bit lanes of both 128-bit halves by the same indices (0 to 15, within the half)
  template <ASizeT... Indices>
  [[nodiscard]] PackedInts_256 swizzle8(const PackedInts_256 &values) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    static_assert(sizeof...(Indices) == VectorSizes::X16, "One index per lane of a half");
    static_assert(((Indices < VectorSizes::X16) && ...), "Index is out of range");
    const auto byteIndices = _mm_setr_epi8(static_cast<char>(Indices)...);
    return _mm256_shuffle_epi8(values, _mm256_broadcastsi128_si256(byteIndices));
#else
    return joinHalves(
        swizzle8<Indices...>(_mm256_castsi256_si128(values)), swizzle8<Indices...>(_mm256_extractf128_si256(values, 1))
    );
#endif
  }

  // The 16-bit lane Index (0 to 15) in all lanes of both halves
  template <ASizeT Index>
  [[nodiscard]] PackedInts_256 broadcast16(const PackedInts_256 &values) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
    const auto half = _mm256_extractf128_si256(values, Index / VectorSizes::X8);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_broadcastw_epi16(_mm_srli_si128(half, Index % VectorSizes::X8 * sizeof(Int_16)));
#else
    const auto broadcast = broadcast16<Index % VectorSizes::X8>(half);
    return _mm256_set_m128i(broadcast, broadcast);
#endif
  }

  // The 8-bit lane Index (0 to 31) in all lanes of both halves
  template <ASizeT Index>
  [[nodiscard]] PackedInts_256 broadcast8(const PackedInts_256 &values) noexcept {
    static_assert(Index < VectorSizes::X32, "Index is out of range");
    const auto half = _mm256_extractf128_si256(values, Index / VectorSizes::X16);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_broadcastb_epi8(_mm_srli_si128(half, Index % VectorSizes::X16));
#else
    const auto broadcast = broadcast8<Index % VectorSizes::X16>(half);
    return _mm256_set_m128i(broadcast, broadcast);
#endif
  }
}
