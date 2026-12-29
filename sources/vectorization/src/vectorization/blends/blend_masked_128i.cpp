#include "vectorization/blends/blend_masked_128i.h"

namespace vectorization {
  PackedInts_128
  blendMasked(const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask) noexcept {
    return _mm_blendv_epi8(onBitNotSet, onBitSet, mask);
  }

  PackedInts_128
  blendMasked16(
      const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask
  ) noexcept {
    return _mm_blendv_epi8(onBitNotSet, onBitSet, _mm_srai_epi16(mask, 15));
  }

  PackedInts_128
  blendMasked32(
      const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask
  ) noexcept {
    return _mm_castps_si128(
        _mm_blendv_ps(_mm_castsi128_ps(onBitNotSet), _mm_castsi128_ps(onBitSet), _mm_castsi128_ps(mask))
    );
  }

  PackedInts_128
  blendMasked64(
      const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask
  ) noexcept {
    return _mm_castpd_si128(
        _mm_blendv_pd(_mm_castsi128_pd(onBitNotSet), _mm_castsi128_pd(onBitSet), _mm_castsi128_pd(mask))
    );
  }
}
