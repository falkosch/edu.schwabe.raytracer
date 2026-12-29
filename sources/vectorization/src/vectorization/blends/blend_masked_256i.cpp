#include "vectorization/blends/blend_masked_256i.h"

#include "vectorization/functions/shift.h"

namespace vectorization {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256
  blendMasked(const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_blendv_epi8(onBitNotSet, onBitSet, mask);
#else
    const auto lower = _mm_blendv_epi8(
        _mm256_castsi256_si128(onBitNotSet), _mm256_castsi256_si128(onBitSet), _mm256_castsi256_si128(mask)
    );
    const auto upper = _mm_blendv_epi8(
        _mm256_extractf128_si256(onBitNotSet, 1), _mm256_extractf128_si256(onBitSet, 1),
        _mm256_extractf128_si256(mask, 1)
    );
    return joinHalves(lower, upper);
#endif
  }

  PackedInts_256
  blendMasked16(
      const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask
  ) noexcept {
    return blendMasked(onBitNotSet, onBitSet, shiftRightArithmetic16(mask, Int_32{15}));
  }

  PackedInts_256
  blendMasked32(
      const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask
  ) noexcept {
    return _mm256_castps_si256(
        _mm256_blendv_ps(_mm256_castsi256_ps(onBitNotSet), _mm256_castsi256_ps(onBitSet), _mm256_castsi256_ps(mask))
    );
  }

  PackedInts_256
  blendMasked64(
      const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask
  ) noexcept {
    return _mm256_castpd_si256(
        _mm256_blendv_pd(_mm256_castsi256_pd(onBitNotSet), _mm256_castsi256_pd(onBitSet), _mm256_castsi256_pd(mask))
    );
  }
#endif
}
