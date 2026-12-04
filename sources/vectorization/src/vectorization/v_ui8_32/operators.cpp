#include "vectorization/v_ui8_32/operators.h"

#include "vectorization/v_ui8_32/accessors.h"
#include "vectorization/v_ui8_32/constants.h"

#include "vectorization/v_i8_32/accessors.h"
#include "vectorization/v_ui8_16/operators.h"

#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/divide.h"
#include "vectorization/functions/multiply.h"
#include "vectorization/functions/shift.h"

namespace vectorization {
  v_ui8_32 operator!(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi8(v.components, Zero<v_ui8_32::PackedType>());
#else
    return v_ui8_32(!lowerHalf(v), !upperHalf(v));
#endif
  }

  v_ui8_32 operator~(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseNot(v.components);
#else
    return v_ui8_32(~lowerHalf(v), ~upperHalf(v));
#endif
  }

  v_ui8_32 operator+(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_add_epi8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) + lowerHalf(b), upperHalf(a) + upperHalf(b));
#endif
  }

  v_ui8_32 operator-(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_sub_epi8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) - lowerHalf(b), upperHalf(a) - upperHalf(b));
#endif
  }

  v_ui8_32 operator*(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return multiply8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) * lowerHalf(b), upperHalf(a) * upperHalf(b));
#endif
  }

  v_ui8_32 operator/(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return divideUnsigned8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) / lowerHalf(b), upperHalf(a) / upperHalf(b));
#endif
  }

  v_ui8_32 operator%(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return a - a / b * b;
  }

  v_ui8_32 operator&(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseAnd(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) & lowerHalf(b), upperHalf(a) & upperHalf(b));
#endif
  }

  v_ui8_32 operator|(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseOr(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) | lowerHalf(b), upperHalf(a) | upperHalf(b));
#endif
  }

  v_ui8_32 operator^(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return bitwiseXor(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) ^ lowerHalf(b), upperHalf(a) ^ upperHalf(b));
#endif
  }

  v_ui8_32 operator<<(const v_ui8_32 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft8(a.components, count);
#else
    return v_ui8_32(lowerHalf(a) << count, upperHalf(a) << count);
#endif
  }

  v_ui8_32 operator<<(const v_ui8_32 &a, const UInt_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft8(a.components, count);
#else
    return v_ui8_32(lowerHalf(a) << count, upperHalf(a) << count);
#endif
  }

  v_ui8_32 operator<<(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) << lowerHalf(b), upperHalf(a) << upperHalf(b));
#endif
  }

  v_ui8_32 operator<<(const v_ui8_32 &a, const v_i8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftLeft8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) << lowerHalf(b), upperHalf(a) << upperHalf(b));
#endif
  }

  v_ui8_32 operator>>(const v_ui8_32 &a, const Int_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightLogical8(a.components, count);
#else
    return v_ui8_32(lowerHalf(a) >> count, upperHalf(a) >> count);
#endif
  }

  v_ui8_32 operator>>(const v_ui8_32 &a, const UInt_32 count) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightLogical8(a.components, count);
#else
    return v_ui8_32(lowerHalf(a) >> count, upperHalf(a) >> count);
#endif
  }

  v_ui8_32 operator>>(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightLogical8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) >> lowerHalf(b), upperHalf(a) >> upperHalf(b));
#endif
  }

  v_ui8_32 operator>>(const v_ui8_32 &a, const v_i8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return shiftRightLogical8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) >> lowerHalf(b), upperHalf(a) >> upperHalf(b));
#endif
  }

  // There are no unsigned comparisons, but unsigned minima and maxima
  v_ui8_32 operator<=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi8(a.components, _mm256_min_epu8(a.components, b.components));
#else
    return v_ui8_32(lowerHalf(a) <= lowerHalf(b), upperHalf(a) <= upperHalf(b));
#endif
  }

  v_ui8_32 operator>=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi8(a.components, _mm256_max_epu8(a.components, b.components));
#else
    return v_ui8_32(lowerHalf(a) >= lowerHalf(b), upperHalf(a) >= upperHalf(b));
#endif
  }

  v_ui8_32 operator<(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return ~(a >= b);
  }

  v_ui8_32 operator>(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return ~(a <= b);
  }

  v_ui8_32 operator==(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_cmpeq_epi8(a.components, b.components);
#else
    return v_ui8_32(lowerHalf(a) == lowerHalf(b), upperHalf(a) == upperHalf(b));
#endif
  }

  v_ui8_32 operator!=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
    return ~(a == b);
  }

  // clang-format off
  v_ui8_32 &operator+=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a + b; }
  v_ui8_32 &operator-=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a - b; }
  v_ui8_32 &operator*=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a * b; }
  v_ui8_32 &operator/=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a / b; }
  v_ui8_32 &operator%=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a % b; }
  v_ui8_32 &operator&=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a & b; }
  v_ui8_32 &operator|=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a | b; }
  v_ui8_32 &operator^=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a ^ b; }

  v_ui8_32 &operator<<=(v_ui8_32 &a, const Int_32 count) noexcept { return a = a << count; }
  v_ui8_32 &operator<<=(v_ui8_32 &a, const UInt_32 count) noexcept { return a = a << count; }
  v_ui8_32 &operator<<=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a << b; }
  v_ui8_32 &operator<<=(v_ui8_32 &a, const v_i8_32 &b) noexcept { return a = a << b; }

  v_ui8_32 &operator>>=(v_ui8_32 &a, const Int_32 count) noexcept { return a = a >> count; }
  v_ui8_32 &operator>>=(v_ui8_32 &a, const UInt_32 count) noexcept { return a = a >> count; }
  v_ui8_32 &operator>>=(v_ui8_32 &a, const v_ui8_32 &b) noexcept { return a = a >> b; }
  v_ui8_32 &operator>>=(v_ui8_32 &a, const v_i8_32 &b) noexcept { return a = a >> b; }
  // clang-format on

  std::ostream &operator<<(std::ostream &stream, const v_ui8_32 &v) {
    // the plus promotes to int, as 8-bit integers are characters to a stream
    stream << "{" << +v[Zero<ASizeT>()];
    for (auto i = One<ASizeT>(); i < v_ui8_32::SIZE; ++i) {
      stream << ", " << +v[i];
    }
    return stream << "}";
  }
}
