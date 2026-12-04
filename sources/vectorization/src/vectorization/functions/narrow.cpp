#include "vectorization/functions/narrow.h"

#include "vectorization/constants/values/zero.h"

namespace vectorization {
  // The packing instructions saturate, which changes nothing once the upper halves are 0

  PackedInts_128 narrowTo16(const PackedInts_128 &lower, const PackedInts_128 &upper) noexcept {
    const auto zero = Zero<PackedInts_128>();
    return _mm_packus_epi32(_mm_blend_epi16(lower, zero, 0b10101010), _mm_blend_epi16(upper, zero, 0b10101010));
  }

  PackedInts_128 narrowTo8(const PackedInts_128 &lower, const PackedInts_128 &upper) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    return _mm_packus_epi16(_mm_and_si128(lower, lowerBytes), _mm_and_si128(upper, lowerBytes));
  }
}
