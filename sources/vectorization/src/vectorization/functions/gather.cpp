#include "vectorization/functions/gather.h"

namespace vectorization {
  PackedFloat4_128 gather(const Float_32 *values, const PackedInts_128 &indices) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_i32gather_ps(values, indices, sizeof(Float_32));
#else
    // each lane loaded into a register of its own (the lanes above it zero), then joined: no store to load from
    const auto x = _mm_load_ss(values + _mm_cvtsi128_si32(indices));
    const auto y = _mm_load_ss(values + _mm_extract_epi32(indices, 1));
    const auto z = _mm_load_ss(values + _mm_extract_epi32(indices, 2));
    const auto w = _mm_load_ss(values + _mm_extract_epi32(indices, 3));
    return _mm_movelh_ps(_mm_unpacklo_ps(x, y), _mm_unpacklo_ps(z, w));
#endif
  }

  PackedFloat2_128 gather(const Float_64 *values, const PackedInts_128 &indices) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm_i64gather_pd(values, indices, sizeof(Float_64));
#else
    return _mm_loadh_pd(_mm_load_sd(values + _mm_cvtsi128_si64(indices)), values + _mm_extract_epi64(indices, 1));
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 gather(const Float_32 *values, const PackedInts_256 &indices) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_i32gather_ps(values, indices, sizeof(Float_32));
#else
    return _mm256_set_m128(
        gather(values, _mm256_extractf128_si256(indices, 1)), gather(values, _mm256_castsi256_si128(indices))
    );
#endif
  }

  PackedFloat4_256 gather(const Float_64 *values, const PackedInts_256 &indices) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_i64gather_pd(values, indices, sizeof(Float_64));
#else
    return _mm256_set_m128d(
        gather(values, _mm256_extractf128_si256(indices, 1)), gather(values, _mm256_castsi256_si128(indices))
    );
#endif
  }
#endif
}
