#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // The selectors as bits, the first one as the lowest
  template <bool... Selects>
  [[nodiscard]] consteval int blendMaskBits() noexcept {
    constexpr bool selects[]{Selects...};
    auto bits = 0;
    for (ASizeT i = 0; i < sizeof...(Selects); ++i) {
      bits |= static_cast<int>(selects[i]) << i;
    }
    return bits;
  }

  // Blends 16-bit lanes: lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  [[nodiscard]] PackedInts_128 blend16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    static_assert(sizeof...(Selects) == VectorSizes::X8, "One selector per lane");
    if constexpr (!(Selects || ...)) {
      return a;
    } else if constexpr ((Selects && ...)) {
      return b;
    } else {
      return _mm_blend_epi16(a, b, blendMaskBits<Selects...>());
    }
  }

  // Blends 8-bit lanes: lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  [[nodiscard]] PackedInts_128 blend8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    static_assert(sizeof...(Selects) == VectorSizes::X16, "One selector per lane");
    if constexpr (!(Selects || ...)) {
      return a;
    } else if constexpr ((Selects && ...)) {
      return b;
    } else {
      return _mm_blendv_epi8(a, b, _mm_setr_epi8(static_cast<char>(Selects ? -1 : 0)...));
    }
  }
}
