#pragma once

#include "vectorization/architecture.h"

#include "blend_128i.h"
#include "blend_masked_256i.h"

namespace vectorization {
  template <bool SelectX1, bool SelectX2, bool SelectX3, bool SelectX4,
            bool SelectX5, bool SelectX6, bool SelectX7, bool SelectX8>
  [[nodiscard]] PackedInts_256 blend(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    constexpr auto blendMask = (SelectX1 & 1) | ((SelectX2 & 1) << 1) | ((SelectX3 & 1) << 2) | ((SelectX4 & 1) << 3)
                               | ((SelectX5 & 1) << 4) | ((SelectX6 & 1) << 5) | ((SelectX7 & 1) << 6)
                               | ((SelectX8 & 1) << 7);
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_blend_epi32(a, b, blendMask);
#else
    return _mm256_castps_si256(
        _mm256_blend_ps(_mm256_castsi256_ps(a), _mm256_castsi256_ps(b), blendMask)
    );
#endif
  }

  template <>
  [[nodiscard]] PackedInts_256 blend<false, false, false, false, false, false, false, false>(
      const PackedInts_256 &a, const PackedInts_256 &b
  ) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  blend<true, true, true, true, true, true, true, true>(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // Blends 16-bit lanes: lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  [[nodiscard]] PackedInts_256 blend16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    static_assert(sizeof...(Selects) == VectorSizes::X16, "One selector per lane");
    [[maybe_unused]] constexpr auto blendMask = blendMaskBits<Selects...>();
    if constexpr (!(Selects || ...)) {
      return a;
    } else if constexpr ((Selects && ...)) {
      return b;
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    } else if constexpr ((blendMask & 0xFF) == blendMask >> 8) {
      // the instruction blends both halves by the same eight bits
      return _mm256_blend_epi16(a, b, blendMask & 0xFF);
#endif
    } else {
      return blendMasked(a, b, _mm256_setr_epi16(static_cast<short>(Selects ? -1 : 0)...));
    }
  }

  // Blends 8-bit lanes: lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  [[nodiscard]] PackedInts_256 blend8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    static_assert(sizeof...(Selects) == VectorSizes::X32, "One selector per lane");
    if constexpr (!(Selects || ...)) {
      return a;
    } else if constexpr ((Selects && ...)) {
      return b;
    } else {
      return blendMasked(a, b, _mm256_setr_epi8(static_cast<char>(Selects ? -1 : 0)...));
    }
  }
}
