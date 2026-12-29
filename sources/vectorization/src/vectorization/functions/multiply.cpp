#include "vectorization/functions/multiply.h"

namespace vectorization {
  PackedFloat4_128 multiply(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept {
    return _mm_mul_ps(a, b);
  }

  PackedFloat2_128 multiply(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept {
    return _mm_mul_pd(a, b);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 multiply(const PackedFloat8_256 &a, const PackedFloat8_256 &b) noexcept {
    return _mm256_mul_ps(a, b);
  }

  PackedFloat4_256 multiply(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept {
    return _mm256_mul_pd(a, b);
  }
#endif

  PackedFloat4_128 multiplyX(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept {
    return _mm_mul_ss(a, b);
  }

  PackedFloat2_128 multiplyX(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept {
    return _mm_mul_sd(a, b);
  }

  // There is no 8-bit product: 16-bit ones of the even lanes (the lower bytes of the 16-bit lanes) and of the odd ones,
  // whose second factor stays in the upper byte and so puts their product there.

  PackedInts_128 multiply8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto lowerBytes = _mm_set1_epi16(0x00FF);
    const auto even = _mm_and_si128(_mm_mullo_epi16(a, b), lowerBytes);
    const auto odd = _mm_mullo_epi16(_mm_srli_epi16(a, 8), _mm_andnot_si128(lowerBytes, b));
    return _mm_or_si128(even, odd);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 multiply8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto lowerBytes = _mm256_set1_epi16(0x00FF);
    const auto even = _mm256_and_si256(_mm256_mullo_epi16(a, b), lowerBytes);
    const auto odd = _mm256_mullo_epi16(_mm256_srli_epi16(a, 8), _mm256_andnot_si256(lowerBytes, b));
    return _mm256_or_si256(even, odd);
#else
    return joinHalves(
        multiply8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        multiply8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
#endif
  }
#endif

  // No instruction below AVX-512 multiplies 64-bit lanes: by their 32-bit halves, the product of the upper two lies
  // beyond the 64 bits
  PackedInts_128 multiply64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    const auto crossed =
        _mm_add_epi64(_mm_mul_epu32(_mm_srli_epi64(a, 32), b), _mm_mul_epu32(a, _mm_srli_epi64(b, 32)));
    return _mm_add_epi64(_mm_mul_epu32(a, b), _mm_slli_epi64(crossed, 32));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 multiply64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto crossed =
        _mm256_add_epi64(_mm256_mul_epu32(_mm256_srli_epi64(a, 32), b), _mm256_mul_epu32(a, _mm256_srli_epi64(b, 32)));
    return _mm256_add_epi64(_mm256_mul_epu32(a, b), _mm256_slli_epi64(crossed, 32));
#else
    return joinHalves(
        multiply64(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        multiply64(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
#endif
  }
#endif
}
