#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Swizzles 16-bit lanes: lane i of the result is the lane of values that index i names
  template <ASizeT... Indices>
  [[nodiscard]] PackedInts_128 swizzle16(const PackedInts_128 &values) noexcept {
    static_assert(sizeof...(Indices) == VectorSizes::X8, "One index per lane");
    static_assert(((Indices < VectorSizes::X8) && ...), "Index is out of range");
    // the indices of the lanes' lower and upper bytes
    return _mm_shuffle_epi8(values, _mm_setr_epi16(static_cast<short>(Indices * 2 | (Indices * 2 + 1) << 8)...));
  }

  // Swizzles 8-bit lanes: lane i of the result is the lane of values that index i names
  template <ASizeT... Indices>
  [[nodiscard]] PackedInts_128 swizzle8(const PackedInts_128 &values) noexcept {
    static_assert(sizeof...(Indices) == VectorSizes::X16, "One index per lane");
    static_assert(((Indices < VectorSizes::X16) && ...), "Index is out of range");
    return _mm_shuffle_epi8(values, _mm_setr_epi8(static_cast<char>(Indices)...));
  }

  // The 16-bit lane Index in all lanes
  template <ASizeT Index>
  [[nodiscard]] PackedInts_128 broadcast16(const PackedInts_128 &values) noexcept {
    static_assert(Index < VectorSizes::X8, "Index is out of range");
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_broadcastw_epi16(_mm_srli_si128(values, Index * sizeof(Int_16)));
#else
    return swizzle16<Index, Index, Index, Index, Index, Index, Index, Index>(values);
#endif
  }

  // The 8-bit lane Index in all lanes
  template <ASizeT Index>
  [[nodiscard]] PackedInts_128 broadcast8(const PackedInts_128 &values) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_broadcastb_epi8(_mm_srli_si128(values, Index));
#else
    return _mm_shuffle_epi8(values, _mm_set1_epi8(static_cast<char>(Index)));
#endif
  }
}
