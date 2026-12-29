#include "vectorization/conversions/complex.h"

#include "vectorization/functions/narrow.h"
#include "vectorization/selects/selects_generic.h"

#include <limits>

namespace vectorization {
  template <>
  v_i32_4 convert<v_i32_4>(const bool v) noexcept {
    return v_i32_4(boolMask<Int_32>(v));
  }

  template <>
  v_ui32_4 convert<v_ui32_4>(const bool v) noexcept {
    return convert<v_i32_4>(v).components;
  }

  template <>
  v_i32_4 convert<v_i32_4>(const bool a, const bool b) noexcept {
    return v_i32_4(boolMask<Int_32>(a), boolMask<Int_32>(b));
  }

  template <>
  v_ui32_4 convert<v_ui32_4>(const bool a, const bool b) noexcept {
    return convert<v_i32_4>(a, b).components;
  }

  template <>
  v_i64_4 convert<v_i64_4>(const bool v) noexcept {
    return v_i64_4(boolMask<Int_64>(v));
  }

  template <>
  v_ui64_4 convert<v_ui64_4>(const bool v) noexcept {
    return v_ui64_4(boolMask<UInt_64>(v));
  }

  template <>
  v_i64_4 convert<v_i64_4>(const bool a, const bool b) noexcept {
    return v_i64_4(boolMask<Int_64>(a), boolMask<Int_64>(b));
  }

  template <>
  v_ui64_4 convert<v_ui64_4>(const bool a, const bool b) noexcept {
    return v_ui64_4(boolMask<UInt_64>(a), boolMask<UInt_64>(b));
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui32_4 &v) noexcept {
    return vectorization::_mm_cvtepu32_ps(v.components);
  }

  template <>
  v_f32_8 convert<v_f32_8>(const v_ui32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return vectorization::_mm256_cvtepu32_ps(v.components);
#else
    return {{vectorization::_mm_cvtepu32_ps(v.components.lo), vectorization::_mm_cvtepu32_ps(v.components.hi)}};
#endif
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_i32_4 &v) noexcept {
    return _mm_cvtepi32_ps(v.components);
  }

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_i32_4 &v) noexcept {
    // a negative value wraps around, as the scalar conversion's
    return _mm_cvtepi32_epi64(v.components);
  }

  template <>
  v_i32_4 convert<v_i32_4>(const v_f32_4 &v) noexcept {
    return _mm_cvtps_epi32(v.components);
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_4 &v) noexcept {
    return v;
  }

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_f32_4 &v) noexcept {
    // no instruction below AVX-512 converts to unsigned 64-bit integers: the signed one ends at 2^63
    return v_ui64_2(convert<UInt_64>(x(v)), convert<UInt_64>(y(v)));
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_3 &v) noexcept {
    return v;
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v) noexcept {
    return zeroW(v_f32_4(v.components));
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_3 &v, const v_f32_3::ValueType w) noexcept {
    return replaceW(v_f32_4(v.components), w);
  }

  template <>
  v_i32_3 convert<v_i32_3>(const v_i32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_i32_3 convert<v_i32_3>(const v_i32_3 &v) noexcept {
    return v;
  }

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_3 &v) noexcept {
    return zeroW(v_i32_4(v.components));
  }

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_3 &v, const v_i32_3::ValueType w) noexcept {
    return replaceW(v_i32_4(v.components), w);
  }

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_ui32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_ui32_3 &v) noexcept {
    return v;
  }

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_3 &v) noexcept {
    return zeroW(v_ui32_4(v.components));
  }

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_3 &v, const v_ui32_3::ValueType w) noexcept {
    return replaceW(v_ui32_4(v.components), w);
  }

  template <>
  v_ui32_3 convert<v_ui32_3>(const v_i32_3 &v) noexcept {
    return v.components;
  }

  template <>
  v_i32_3 convert<v_i32_3>(const v_ui32_3 &v) noexcept {
    return v.components;
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_i32_3 &v) noexcept {
    return convert<v_f32_4>(v_i32_4(v.components)).components;
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_ui32_3 &v) noexcept {
    return convert<v_f32_4>(v_ui32_4(v.components)).components;
  }

  template <>
  v_i32_3 convert<v_i32_3>(const v_f32_3 &v) noexcept {
    return convert<v_i32_4>(v_f32_4(v.components)).components;
  }

  template <>
  v_i32_3 convert<v_i32_3>(const v_f32_4 &v) noexcept {
    return convert<v_i32_4>(v).components;
  }

  template <>
  v_i32_2 convert<v_i32_2>(const v_i32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_i32_2 convert<v_i32_2>(const v_i32_2 &v) noexcept {
    return v;
  }

  template <>
  v_i32_4 convert<v_i32_4>(const v_i32_2 &v) noexcept {
    return blend<false, false, true, true>(v_i32_4(v.components), Zero<v_i32_4>());
  }

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_ui32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_ui32_2 &v) noexcept {
    return v;
  }

  template <>
  v_ui32_4 convert<v_ui32_4>(const v_ui32_2 &v) noexcept {
    return blend<false, false, true, true>(v_ui32_4(v.components), Zero<v_ui32_4>());
  }

  template <>
  v_ui32_2 convert<v_ui32_2>(const v_i32_2 &v) noexcept {
    return v.components;
  }

  template <>
  v_i32_2 convert<v_i32_2>(const v_ui32_2 &v) noexcept {
    return v.components;
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_i32_2 &v) noexcept {
    return convert<v_f32_4>(v_i32_4(v.components)).components;
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_ui32_2 &v) noexcept {
    return convert<v_f32_4>(v_ui32_4(v.components)).components;
  }

  template <>
  v_i32_2 convert<v_i32_2>(const v_f32_2 &v) noexcept {
    return convert<v_i32_4>(v_f32_4(v.components)).components;
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_3 &v) noexcept {
    return v.components;
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_f32_2 &v) noexcept {
    return v;
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_f32_2 &v) noexcept {
    return blend<false, false, true, true>(v_f32_4(v.components), Zero<v_f32_4>());
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_f32_2 &v) noexcept {
    return convert<v_f32_4>(v).components;
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_ui64_2 &v) noexcept {
    return v_f32_4(convert<Float_32>(x(v)), convert<Float_32>(y(v)));
  }

  template <>
  v_f32_2 convert<v_f32_2>(const v_ui64_2 &v) noexcept {
    return v_f32_2(convert<Float_32>(x(v)), convert<Float_32>(y(v)));
  }

  template <>
  v_i16_16 convert<v_i16_16>(const v_i8_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cvtepi8_epi16(v.components);
#else
    const auto lower = _mm_cvtepi8_epi16(v.components);
    const auto upper = _mm_cvtepi8_epi16(_mm_srli_si128(v.components, 8));
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return joinHalves(lower, upper);
#else
    return {{lower, upper}};
#endif
#endif
  }

  template <>
  v_ui16_16 convert<v_ui16_16>(const v_ui8_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cvtepu8_epi16(v.components);
#else
    const auto lower = _mm_cvtepu8_epi16(v.components);
    const auto upper = _mm_cvtepu8_epi16(_mm_srli_si128(v.components, 8));
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return joinHalves(lower, upper);
#else
    return {{lower, upper}};
#endif
#endif
  }

  template <>
  v_i32_8 convert<v_i32_8>(const v_i16_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cvtepi16_epi32(v.components);
#else
    const auto lower = _mm_cvtepi16_epi32(v.components);
    const auto upper = _mm_cvtepi16_epi32(_mm_srli_si128(v.components, 8));
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return joinHalves(lower, upper);
#else
    return {{lower, upper}};
#endif
#endif
  }

  template <>
  v_ui32_8 convert<v_ui32_8>(const v_ui16_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cvtepu16_epi32(v.components);
#else
    const auto lower = _mm_cvtepu16_epi32(v.components);
    const auto upper = _mm_cvtepu16_epi32(_mm_srli_si128(v.components, 8));
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return joinHalves(lower, upper);
#else
    return {{lower, upper}};
#endif
#endif
  }

  template <>
  v_i8_16 convert<v_i8_16>(const v_i16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return narrowTo8(_mm256_castsi256_si128(v.components), _mm256_extractf128_si256(v.components, 1));
#else
    return narrowTo8(v.components.lo, v.components.hi);
#endif
  }

  template <>
  v_ui8_16 convert<v_ui8_16>(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return narrowTo8(_mm256_castsi256_si128(v.components), _mm256_extractf128_si256(v.components, 1));
#else
    return narrowTo8(v.components.lo, v.components.hi);
#endif
  }

  template <>
  v_i16_8 convert<v_i16_8>(const v_i32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return narrowTo16(_mm256_castsi256_si128(v.components), _mm256_extractf128_si256(v.components, 1));
#else
    return narrowTo16(v.components.lo, v.components.hi);
#endif
  }

  template <>
  v_ui16_8 convert<v_ui16_8>(const v_ui32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return narrowTo16(_mm256_castsi256_si128(v.components), _mm256_extractf128_si256(v.components, 1));
#else
    return narrowTo16(v.components.lo, v.components.hi);
#endif
  }

  template <>
  v_f32_8 convert<v_f32_8>(const v_i32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtepi32_ps(v.components);
#else
    return {{_mm_cvtepi32_ps(v.components.lo), _mm_cvtepi32_ps(v.components.hi)}};
#endif
  }

  template <>
  v_i32_8 convert<v_i32_8>(const v_f32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtps_epi32(v.components);
#else
    return {{_mm_cvtps_epi32(v.components.lo), _mm_cvtps_epi32(v.components.hi)}};
#endif
  }

  template <>
  v_ui32_8 convert<v_ui32_8>(const v_f32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtps_epi32(v.components);
#else
    return {{_mm_cvtps_epi32(v.components.lo), _mm_cvtps_epi32(v.components.hi)}};
#endif
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_f32_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtps_pd(v.components);
#else
    return {{_mm_cvtps_pd(v.components), _mm_cvtps_pd(_mm_movehl_ps(v.components, v.components))}};
#endif
  }

  template <>
  v_f64_8 convert<v_f64_8>(const v_f32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return v_f64_8(
        convert<v_f64_4>(v_f32_4(_mm256_castps256_ps128(v.components))),
        convert<v_f64_4>(v_f32_4(_mm256_extractf128_ps(v.components, 1)))
    );
#else
    return v_f64_8(convert<v_f64_4>(v_f32_4(v.components.lo)), convert<v_f64_4>(v_f32_4(v.components.hi)));
#endif
  }

  template <>
  v_f32_4 convert<v_f32_4>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtpd_ps(v.components);
#else
    return _mm_movelh_ps(_mm_cvtpd_ps(v.components.lo), _mm_cvtpd_ps(v.components.hi));
#endif
  }

  template <>
  v_f32_8 convert<v_f32_8>(const v_f64_8 &v) noexcept {
    return v_f32_8(convert<v_f32_4>(lowerHalf(v)), convert<v_f32_4>(upperHalf(v)));
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_i32_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_cvtepi32_pd(v.components);
#else
    return {{_mm_cvtepi32_pd(v.components), _mm_cvtepi32_pd(_mm_unpackhi_epi64(v.components, v.components))}};
#endif
  }

  template <>
  v_f64_8 convert<v_f64_8>(const v_i32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return v_f64_8(
        convert<v_f64_4>(v_i32_4(_mm256_castsi256_si128(v.components))),
        convert<v_f64_4>(v_i32_4(_mm256_extractf128_si256(v.components, 1)))
    );
#else
    return v_f64_8(convert<v_f64_4>(v_i32_4(v.components.lo)), convert<v_f64_4>(v_i32_4(v.components.hi)));
#endif
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_ui32_4 &v) noexcept {
    // The signed integers are the unsigned ones less 2^31 with the highest bit flipped.
    const auto shifted = _mm_xor_si128(v.components, _mm_set1_epi32(std::numeric_limits<Int_32>::min()));
    return convert<v_f64_4>(v_i32_4(shifted)) + v_f64_4(2147483648.0);
  }

  template <>
  v_f64_8 convert<v_f64_8>(const v_ui32_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return v_f64_8(
        convert<v_f64_4>(v_ui32_4(_mm256_castsi256_si128(v.components))),
        convert<v_f64_4>(v_ui32_4(_mm256_extractf128_si256(v.components, 1)))
    );
#else
    return v_f64_8(convert<v_f64_4>(v_ui32_4(v.components.lo)), convert<v_f64_4>(v_ui32_4(v.components.hi)));
#endif
  }

  template <>
  v_ui32_8 convert<v_ui32_8>(const v_f64_8 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_insertf128_si256(
        _mm256_castsi128_si256(_mm256_cvtpd_epi32(v.components.lo)), _mm256_cvtpd_epi32(v.components.hi), 1
    );
#else
    const auto lower = lowerHalf(v);
    const auto upper = upperHalf(v);
    return {{
        _mm_unpacklo_epi64(_mm_cvtpd_epi32(lower.components.lo), _mm_cvtpd_epi32(lower.components.hi)),
        _mm_unpacklo_epi64(_mm_cvtpd_epi32(upper.components.lo), _mm_cvtpd_epi32(upper.components.hi))
    }};
#endif
  }

  template <>
  v_f64_3 convert<v_f64_3>(const v_f64_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_f64_3 convert<v_f64_3>(const v_f64_3 &v) noexcept {
    return v;
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_3 &v) noexcept {
    return zeroW(v_f64_4(v.components));
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_3 &v, const v_f64_3::ValueType w) noexcept {
    return replaceW(v_f64_4(v.components), w);
  }

  template <>
  v_f64_3 convert<v_f64_3>(const v_f32_3 &v) noexcept {
    return convert<v_f64_4>(v_f32_4(v.components)).components;
  }

  template <>
  v_f32_3 convert<v_f32_3>(const v_f64_3 &v) noexcept {
    return convert<v_f32_4>(v_f64_4(v.components)).components;
  }

  template <>
  v_i64_3 convert<v_i64_3>(const v_i64_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_i64_3 convert<v_i64_3>(const v_i64_3 &v) noexcept {
    return v;
  }

  template <>
  v_i64_4 convert<v_i64_4>(const v_i64_3 &v) noexcept {
    return zeroW(v_i64_4(v.components));
  }

  template <>
  v_i64_4 convert<v_i64_4>(const v_i64_3 &v, const v_i64_3::ValueType w) noexcept {
    return replaceW(v_i64_4(v.components), w);
  }

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_ui64_4 &v) noexcept {
    return v.components;
  }

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_ui64_3 &v) noexcept {
    return v;
  }

  template <>
  v_ui64_4 convert<v_ui64_4>(const v_ui64_3 &v) noexcept {
    return zeroW(v_ui64_4(v.components));
  }

  template <>
  v_ui64_4 convert<v_ui64_4>(const v_ui64_3 &v, const v_ui64_3::ValueType w) noexcept {
    return replaceW(v_ui64_4(v.components), w);
  }

  template <>
  v_ui64_3 convert<v_ui64_3>(const v_i64_3 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return v.components;
#else
    // pairs of halves of their own type
    return v_ui64_3::PackedType{v.components.lo, v.components.hi};
#endif
  }

  template <>
  v_i64_3 convert<v_i64_3>(const v_ui64_3 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return v.components;
#else
    return v_i64_3::PackedType{v.components.lo, v.components.hi};
#endif
  }

  template <>
  v_f64_3 convert<v_f64_3>(const v_i64_3 &v) noexcept {
    return convert<v_f64_4>(v_i64_4(v.components)).components;
  }

  template <>
  v_i64_3 convert<v_i64_3>(const v_f64_3 &v) noexcept {
    return convert<v_i64_4>(v_f64_4(v.components)).components;
  }

  template <>
  v_i64_3 convert<v_i64_3>(const v_f64_4 &v) noexcept {
    return convert<v_i64_4>(v).components;
  }

  namespace {
    // 2^52 + 2^51: added to an integer of a smaller magnitude, a double whose lowest bits hold the integer
    constexpr Int_64 INTEGER_MAGIC_BITS = 0x4338000000000000;
    constexpr Float_64 INTEGER_MAGIC = 6755399441055744.0;

    v_f64_4 bitsAsDoubles(const v_i64_4 &bits) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      return _mm256_castsi256_pd(bits.components);
#else
      return {{_mm_castsi128_pd(bits.components.lo), _mm_castsi128_pd(bits.components.hi)}};
#endif
    }

    v_i64_4 doublesAsBits(const v_f64_4 &doubles) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      return _mm256_castpd_si256(doubles.components);
#else
      return {{_mm_castpd_si128(doubles.components.lo), _mm_castpd_si128(doubles.components.hi)}};
#endif
    }
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_i64_4 &v) noexcept {
    return bitsAsDoubles(v + v_i64_4(INTEGER_MAGIC_BITS)) - v_f64_4(INTEGER_MAGIC);
  }

  template <>
  v_f64_2 convert<v_f64_2>(const v_i64_4 &v) noexcept {
    return convert<v_f64_2>(convert<v_f64_4>(v));
  }

  template <>
  v_i64_4 convert<v_i64_4>(const v_f64_4 &v) noexcept {
    return doublesAsBits(v + v_f64_4(INTEGER_MAGIC)) - v_i64_4(INTEGER_MAGIC_BITS);
  }

  template <>
  v_i64_8 convert<v_i64_8>(const v_f64_8 &v) noexcept {
    return v_i64_8(convert<v_i64_4>(lowerHalf(v)), convert<v_i64_4>(upperHalf(v)));
  }

  template <>
  v_f64_2 convert<v_f64_2>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_castpd256_pd128(v.components);
#else
    return v.components.lo;
#endif
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_f64_2 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return joinHalves(v.components, Zero<PackedFloat2_128>());
#else
    return {{v.components, Zero<PackedFloat2_128>()}};
#endif
  }

  template <>
  v_ui64_2 convert<v_ui64_2>(const v_f64_4 &v) noexcept {
    return v_ui64_2(convert<UInt_64>(x(v)), convert<UInt_64>(y(v)));
  }

  template <>
  v_f64_4 convert<v_f64_4>(const v_ui64_2 &v) noexcept {
    return v_f64_4(convert<Float_64>(x(v)), convert<Float_64>(y(v)));
  }

  template <>
  v_f64_2 convert<v_f64_2>(const v_ui64_2 &v) noexcept {
    return v_f64_2(convert<Float_64>(x(v)), convert<Float_64>(y(v)));
  }

  template <>
  v_f64_2 convert<v_f64_2>(const v_i64_2 &v) noexcept {
    return v_f64_2(convert<Float_64>(x(v)), convert<Float_64>(y(v)));
  }
}
