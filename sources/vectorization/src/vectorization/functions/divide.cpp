#include "vectorization/functions/divide.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"
#include "vectorization/functions/multiply.h"
#include "vectorization/functions/narrow.h"
#include "vectorization/functions/negative_multiply_add.h"

#include <cassert>
#include <limits>

namespace vectorization {
  Int_8 divide(const Int_8 a, const Int_8 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return static_cast<Int_8>(a / b);
  }

  UInt_8 divide(const UInt_8 a, const UInt_8 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return static_cast<UInt_8>(a / b);
  }

  Int_16 divide(const Int_16 a, const Int_16 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return static_cast<Int_16>(a / b);
  }

  UInt_16 divide(const UInt_16 a, const UInt_16 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return static_cast<UInt_16>(a / b);
  }

  Int_32 divide(const Int_32 a, const Int_32 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return a / b;
  }

  UInt_32 divide(const UInt_32 a, const UInt_32 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return a / b;
  }

  Int_64 divide(const Int_64 a, const Int_64 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return a / b;
  }

  UInt_64 divide(const UInt_64 a, const UInt_64 b) noexcept {
    assert(b != 0 && "integer division by zero");
    return a / b;
  }

  Float_32 divide(const Float_32 a, const Float_32 b) noexcept {
#ifdef VECTORIZATION_APPROXIMATIONS
#ifdef VECTORIZATION_FINE_APPROXIMATIONS
    const auto two = Two<PackedFloat4_128>();
    const auto bs = _mm_set_ss(b);
    const auto x0 = _mm_rcp_ss(bs);
    const auto x1 = multiplyX(negativeMultiplyAddX(bs, x0, two), x0);
    return x(multiplyX(_mm_set_ss(a), multiplyX(negativeMultiplyAddX(bs, x1, two), x1)));
#else
    return x(_mm_mul_ss(_mm_set_ss(a), _mm_rcp_ss(_mm_set_ss(b))));
#endif
#else
    return x(_mm_div_ss(_mm_set_ss(a), _mm_set_ss(b)));
#endif
  }

  Float_64 divide(const Float_64 a, const Float_64 b) noexcept {
    return a / b;
  }

  PackedFloat4_128 divide(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept {
#ifdef VECTORIZATION_APPROXIMATIONS
#ifdef VECTORIZATION_FINE_APPROXIMATIONS
    const auto two = Two<PackedFloat4_128>();
    const auto x0 = _mm_rcp_ps(b);
    const auto x1 = multiply(negativeMultiplyAdd(b, x0, two), x0);
    return multiply(a, multiply(negativeMultiplyAdd(b, x1, two), x1));
#else
    return _mm_mul_ps(a, _mm_rcp_ps(b));
#endif
#else
    return _mm_div_ps(a, b);
#endif
  }

  PackedFloat2_128 divide(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept {
    return _mm_div_pd(a, b);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 divide(const PackedFloat8_256 &a, const PackedFloat8_256 &b) noexcept {
#ifdef VECTORIZATION_APPROXIMATIONS
#ifdef VECTORIZATION_FINE_APPROXIMATIONS
    const auto two = Two<PackedFloat8_256>();
    const auto x0 = _mm256_rcp_ps(b);
    const auto x1 = multiply(negativeMultiplyAdd(b, x0, two), x0);
    return multiply(a, multiply(negativeMultiplyAdd(b, x1, two), x1));
#else
    return _mm256_mul_ps(a, _mm256_rcp_ps(b));
#endif
#else
    return _mm256_div_ps(a, b);
#endif
  }

  PackedFloat4_256 divide(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept {
    return _mm256_div_pd(a, b);
  }
#endif

  // -- 8-bit and 16-bit lanes --
  // There is no integer division: the lanes are divided as floats. A quotient of two 16-bit integers that isn't an
  // integer itself is at least 1 / 65535 of its value away from the next one, 256 times a float's rounding error, so
  // that truncating the rounded quotient gives the exact one.

  namespace {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    // Truncated quotients of 32-bit lanes that hold 16-bit values, a division by 0 gives the lowest 32-bit value
    [[nodiscard]] PackedInts_256 divideWidened16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
      return _mm256_cvttps_epi32(_mm256_div_ps(_mm256_cvtepi32_ps(a), _mm256_cvtepi32_ps(b)));
    }
#endif
#else
    PackedInts_128 divideWidened16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
      return _mm_cvttps_epi32(_mm_div_ps(_mm_cvtepi32_ps(a), _mm_cvtepi32_ps(b)));
    }
#endif
  }

  PackedInts_128 divideSigned16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto quotients = divideWidened16(_mm256_cvtepi16_epi32(a), _mm256_cvtepi16_epi32(b));
    return narrowTo16(_mm256_castsi256_si128(quotients), _mm256_extracti128_si256(quotients, 1));
#else
    return narrowTo16(
        divideWidened16(_mm_cvtepi16_epi32(a), _mm_cvtepi16_epi32(b)),
        divideWidened16(_mm_cvtepi16_epi32(_mm_srli_si128(a, 8)), _mm_cvtepi16_epi32(_mm_srli_si128(b, 8)))
    );
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 divideSigned16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideSigned16(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideSigned16(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }
#endif

  PackedInts_128 divideUnsigned16(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    const auto quotients = divideWidened16(_mm256_cvtepu16_epi32(a), _mm256_cvtepu16_epi32(b));
    return narrowTo16(_mm256_castsi256_si128(quotients), _mm256_extracti128_si256(quotients, 1));
#else
    return narrowTo16(
        divideWidened16(_mm_cvtepu16_epi32(a), _mm_cvtepu16_epi32(b)),
        divideWidened16(_mm_cvtepu16_epi32(_mm_srli_si128(a, 8)), _mm_cvtepu16_epi32(_mm_srli_si128(b, 8)))
    );
#endif
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 divideUnsigned16(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideUnsigned16(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideUnsigned16(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }
#endif

  PackedInts_128 divideSigned8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    return narrowTo8(
        divideSigned16(_mm_cvtepi8_epi16(a), _mm_cvtepi8_epi16(b)),
        divideSigned16(_mm_cvtepi8_epi16(_mm_srli_si128(a, 8)), _mm_cvtepi8_epi16(_mm_srli_si128(b, 8)))
    );
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 divideSigned8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideSigned8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideSigned8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }
#endif

  PackedInts_128 divideUnsigned8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    return narrowTo8(
        divideUnsigned16(_mm_cvtepu8_epi16(a), _mm_cvtepu8_epi16(b)),
        divideUnsigned16(_mm_cvtepu8_epi16(_mm_srli_si128(a, 8)), _mm_cvtepu8_epi16(_mm_srli_si128(b, 8)))
    );
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 divideUnsigned8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideUnsigned8(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideUnsigned8(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }
#endif

  // -- 32-bit lanes --
  // As doubles, by the same argument: two quotients lie at least 1 / 2^32 of their value apart, 2^20 times a double's
  // rounding error.

  namespace {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    [[nodiscard]] PackedInts_128 truncatedQuotients(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept {
      return _mm256_cvttpd_epi32(_mm256_div_pd(a, b));
    }

    // for quotients below 2^32: the instruction's integers are signed, so 2^31 below them and back
    [[nodiscard]] PackedInts_128 truncatedUnsignedQuotients(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
      const auto highBit = _mm_set1_epi32(std::numeric_limits<Int_32>::min());
      const auto half = _mm256_set1_pd(2147483648.0);
      const auto wideA = _mm256_add_pd(_mm256_cvtepi32_pd(_mm_xor_si128(a, highBit)), half);
      const auto wideB = _mm256_add_pd(_mm256_cvtepi32_pd(_mm_xor_si128(b, highBit)), half);
      const auto quotients = _mm256_floor_pd(_mm256_div_pd(wideA, wideB));
      return _mm_xor_si128(_mm256_cvttpd_epi32(_mm256_sub_pd(quotients, half)), highBit);
    }
#else
    // of the lower two lanes, in the lower half
    [[nodiscard]] PackedInts_128 truncatedQuotients(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
      return _mm_cvttpd_epi32(_mm_div_pd(_mm_cvtepi32_pd(a), _mm_cvtepi32_pd(b)));
    }

    [[nodiscard]] PackedInts_128 truncatedUnsignedHalf(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
      const auto highBit = _mm_set1_epi32(std::numeric_limits<Int_32>::min());
      const auto half = _mm_set1_pd(2147483648.0);
      const auto wideA = _mm_add_pd(_mm_cvtepi32_pd(_mm_xor_si128(a, highBit)), half);
      const auto wideB = _mm_add_pd(_mm_cvtepi32_pd(_mm_xor_si128(b, highBit)), half);
      const auto quotients = _mm_floor_pd(_mm_div_pd(wideA, wideB));
      return _mm_xor_si128(_mm_cvttpd_epi32(_mm_sub_pd(quotients, half)), highBit);
    }

    [[nodiscard]] PackedInts_128 truncatedUnsignedQuotients(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
      return _mm_unpacklo_epi64(
          truncatedUnsignedHalf(a, b), truncatedUnsignedHalf(_mm_unpackhi_epi64(a, a), _mm_unpackhi_epi64(b, b))
      );
    }
#endif

    // 0 where the divisor is
    [[nodiscard]] PackedInts_128 zeroWhereZero(const PackedInts_128 &quotients, const PackedInts_128 &b) noexcept {
      return _mm_andnot_si128(_mm_cmpeq_epi32(b, _mm_setzero_si128()), quotients);
    }
  }

  PackedInts_128 divideSigned32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    // (the lowest value by -1 gives 2^31, which the conversion turns into the lowest value again)
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return zeroWhereZero(truncatedQuotients(_mm256_cvtepi32_pd(a), _mm256_cvtepi32_pd(b)), b);
#else
    return zeroWhereZero(
        _mm_unpacklo_epi64(
            truncatedQuotients(a, b), truncatedQuotients(_mm_unpackhi_epi64(a, a), _mm_unpackhi_epi64(b, b))
        ),
        b
    );
#endif
  }

  PackedInts_128 divideUnsigned32(const PackedInts_128 &a, const PackedInts_128 &b) noexcept {
    return zeroWhereZero(truncatedUnsignedQuotients(a, b), b);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 divideSigned32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideSigned32(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideSigned32(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }

  PackedInts_256 divideUnsigned32(const PackedInts_256 &a, const PackedInts_256 &b) noexcept {
    return joinHalves(
        divideUnsigned32(_mm256_castsi256_si128(a), _mm256_castsi256_si128(b)),
        divideUnsigned32(_mm256_extractf128_si256(a, 1), _mm256_extractf128_si256(b, 1))
    );
  }
#endif
}
