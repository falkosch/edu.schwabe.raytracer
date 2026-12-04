#include "vectorization/blends/blend_masked_256i.h"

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
    return _mm256_set_m128i(upper, lower);
#endif
  }
#endif
}
