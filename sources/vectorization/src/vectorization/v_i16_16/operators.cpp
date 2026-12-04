#include "vectorization/v_i16_16/operators.h"

#include "vectorization/v_i16_16/accessors.h"
#include "vectorization/v_i16_16/constants.h"

#include "vectorization/v_i16_8/operators.h"
#include "vectorization/v_ui16_16/accessors.h"

#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/divide.h"
#include "vectorization/functions/shift.h"

namespace vectorization {
  v_i16_16 operator-(const v_i16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sub_epi16(Zero<v_i16_16::PackedType>(), v.components);
#else
    return v_i16_16(-lowerHalf(v), -upperHalf(v));
#endif
  }

  v_i16_16 operator!(const v_i16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi16(v.components, Zero<v_i16_16::PackedType>());
#else
    return v_i16_16(!lowerHalf(v), !upperHalf(v));
#endif
  }

  v_i16_16 operator~(const v_i16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseNot(v.components);
#else
    return v_i16_16(~lowerHalf(v), ~upperHalf(v));
#endif
  }

  v_i16_16 operator+(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_add_epi16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) + lowerHalf(b), upperHalf(a) + upperHalf(b));
#endif
  }

  v_i16_16 operator-(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sub_epi16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) - lowerHalf(b), upperHalf(a) - upperHalf(b));
#endif
  }

  v_i16_16 operator*(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_mullo_epi16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) * lowerHalf(b), upperHalf(a) * upperHalf(b));
#endif
  }

  v_i16_16 operator/(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return divideSigned16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) / lowerHalf(b), upperHalf(a) / upperHalf(b));
#endif
  }

  v_i16_16 operator%(const v_i16_16 &a, const v_i16_16 &b) noexcept {
    return a - a / b * b;
  }

  v_i16_16 operator&(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseAnd(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) & lowerHalf(b), upperHalf(a) & upperHalf(b));
#endif
  }

  v_i16_16 operator|(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseOr(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) | lowerHalf(b), upperHalf(a) | upperHalf(b));
#endif
  }

  v_i16_16 operator^(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseXor(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) ^ lowerHalf(b), upperHalf(a) ^ upperHalf(b));
#endif
  }

  v_i16_16 operator<<(const v_i16_16 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft16(a.components, count);
#else
    return v_i16_16(lowerHalf(a) << count, upperHalf(a) << count);
#endif
  }

  v_i16_16 operator<<(const v_i16_16 &a, const UInt_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft16(a.components, count);
#else
    return v_i16_16(lowerHalf(a) << count, upperHalf(a) << count);
#endif
  }

  v_i16_16 operator<<(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) << lowerHalf(b), upperHalf(a) << upperHalf(b));
#endif
  }

  v_i16_16 operator<<(const v_i16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) << lowerHalf(b), upperHalf(a) << upperHalf(b));
#endif
  }

  v_i16_16 operator>>(const v_i16_16 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightArithmetic16(a.components, count);
#else
    return v_i16_16(lowerHalf(a) >> count, upperHalf(a) >> count);
#endif
  }

  v_i16_16 operator>>(const v_i16_16 &a, const UInt_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightArithmetic16(a.components, count);
#else
    return v_i16_16(lowerHalf(a) >> count, upperHalf(a) >> count);
#endif
  }

  v_i16_16 operator>>(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightArithmetic16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) >> lowerHalf(b), upperHalf(a) >> upperHalf(b));
#endif
  }

  v_i16_16 operator>>(const v_i16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightArithmetic16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) >> lowerHalf(b), upperHalf(a) >> upperHalf(b));
#endif
  }

  v_i16_16 operator<(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpgt_epi16(b.components, a.components);
#else
    return v_i16_16(lowerHalf(a) < lowerHalf(b), upperHalf(a) < upperHalf(b));
#endif
  }

  v_i16_16 operator>(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpgt_epi16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) > lowerHalf(b), upperHalf(a) > upperHalf(b));
#endif
  }

  v_i16_16 operator<=(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi16(a.components, _mm256_min_epi16(a.components, b.components));
#else
    return v_i16_16(lowerHalf(a) <= lowerHalf(b), upperHalf(a) <= upperHalf(b));
#endif
  }

  v_i16_16 operator>=(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi16(a.components, _mm256_max_epi16(a.components, b.components));
#else
    return v_i16_16(lowerHalf(a) >= lowerHalf(b), upperHalf(a) >= upperHalf(b));
#endif
  }

  v_i16_16 operator==(const v_i16_16 &a, const v_i16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi16(a.components, b.components);
#else
    return v_i16_16(lowerHalf(a) == lowerHalf(b), upperHalf(a) == upperHalf(b));
#endif
  }

  v_i16_16 operator!=(const v_i16_16 &a, const v_i16_16 &b) noexcept {
    return ~(a == b);
  }

  // clang-format off
  v_i16_16 &operator+=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a + b; }
  v_i16_16 &operator-=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a - b; }
  v_i16_16 &operator*=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a * b; }
  v_i16_16 &operator/=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a / b; }
  v_i16_16 &operator%=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a % b; }
  v_i16_16 &operator&=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a & b; }
  v_i16_16 &operator|=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a | b; }
  v_i16_16 &operator^=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a ^ b; }

  v_i16_16 &operator<<=(v_i16_16 &a, const Int_32 count) noexcept { return a = a << count; }
  v_i16_16 &operator<<=(v_i16_16 &a, const UInt_32 count) noexcept { return a = a << count; }
  v_i16_16 &operator<<=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a << b; }
  v_i16_16 &operator<<=(v_i16_16 &a, const v_ui16_16 &b) noexcept { return a = a << b; }

  v_i16_16 &operator>>=(v_i16_16 &a, const Int_32 count) noexcept { return a = a >> count; }
  v_i16_16 &operator>>=(v_i16_16 &a, const UInt_32 count) noexcept { return a = a >> count; }
  v_i16_16 &operator>>=(v_i16_16 &a, const v_i16_16 &b) noexcept { return a = a >> b; }
  v_i16_16 &operator>>=(v_i16_16 &a, const v_ui16_16 &b) noexcept { return a = a >> b; }
  // clang-format on

  std::ostream &operator<<(std::ostream &stream, const v_i16_16 &v) {
    stream << "{" << v[Zero<ASizeT>()];
    for (auto i = One<ASizeT>(); i < v_i16_16::SIZE; ++i) {
      stream << ", " << v[i];
    }
    return stream << "}";
  }
}
