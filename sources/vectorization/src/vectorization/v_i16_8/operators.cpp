#include "vectorization/v_i16_8/operators.h"

#include "vectorization/v_i16_8/constants.h"

#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/divide.h"
#include "vectorization/functions/shift.h"

namespace vectorization {
  v_i16_8 operator-(const v_i16_8 &v) noexcept {
    return _mm_sub_epi16(Zero<v_i16_8::PackedType>(), v.components);
  }

  v_i16_8 operator!(const v_i16_8 &v) noexcept {
    return _mm_cmpeq_epi16(v.components, Zero<v_i16_8::PackedType>());
  }

  v_i16_8 operator~(const v_i16_8 &v) noexcept {
    return bitwiseNot(v.components);
  }

  v_i16_8 operator+(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_add_epi16(a.components, b.components);
  }

  v_i16_8 operator-(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_sub_epi16(a.components, b.components);
  }

  v_i16_8 operator*(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_mullo_epi16(a.components, b.components);
  }

  v_i16_8 operator/(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return divideSigned16(a.components, b.components);
  }

  v_i16_8 operator%(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return a - a / b * b;
  }

  v_i16_8 operator&(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return bitwiseAnd(a.components, b.components);
  }

  v_i16_8 operator|(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return bitwiseOr(a.components, b.components);
  }

  v_i16_8 operator^(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return bitwiseXor(a.components, b.components);
  }

  v_i16_8 operator<<(const v_i16_8 &a, const Int_32 count) noexcept {
    return shiftLeft16(a.components, count);
  }

  v_i16_8 operator<<(const v_i16_8 &a, const UInt_32 count) noexcept {
    return shiftLeft16(a.components, count);
  }

  v_i16_8 operator<<(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return shiftLeft16(a.components, b.components);
  }

  v_i16_8 operator<<(const v_i16_8 &a, const v_ui16_8 &b) noexcept {
    return shiftLeft16(a.components, b.components);
  }

  v_i16_8 operator>>(const v_i16_8 &a, const Int_32 count) noexcept {
    return shiftRightArithmetic16(a.components, count);
  }

  v_i16_8 operator>>(const v_i16_8 &a, const UInt_32 count) noexcept {
    return shiftRightArithmetic16(a.components, count);
  }

  v_i16_8 operator>>(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return shiftRightArithmetic16(a.components, b.components);
  }

  v_i16_8 operator>>(const v_i16_8 &a, const v_ui16_8 &b) noexcept {
    return shiftRightArithmetic16(a.components, b.components);
  }

  v_i16_8 operator<(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_cmpgt_epi16(b.components, a.components);
  }

  v_i16_8 operator>(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_cmpgt_epi16(a.components, b.components);
  }

  v_i16_8 operator<=(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_cmpeq_epi16(a.components, _mm_min_epi16(a.components, b.components));
  }

  v_i16_8 operator>=(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_cmpeq_epi16(a.components, _mm_max_epi16(a.components, b.components));
  }

  v_i16_8 operator==(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return _mm_cmpeq_epi16(a.components, b.components);
  }

  v_i16_8 operator!=(const v_i16_8 &a, const v_i16_8 &b) noexcept {
    return ~(a == b);
  }

  // clang-format off
  v_i16_8 &operator+=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a + b; }
  v_i16_8 &operator-=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a - b; }
  v_i16_8 &operator*=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a * b; }
  v_i16_8 &operator/=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a / b; }
  v_i16_8 &operator%=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a % b; }
  v_i16_8 &operator&=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a & b; }
  v_i16_8 &operator|=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a | b; }
  v_i16_8 &operator^=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a ^ b; }

  v_i16_8 &operator<<=(v_i16_8 &a, const Int_32 count) noexcept { return a = a << count; }
  v_i16_8 &operator<<=(v_i16_8 &a, const UInt_32 count) noexcept { return a = a << count; }
  v_i16_8 &operator<<=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a << b; }
  v_i16_8 &operator<<=(v_i16_8 &a, const v_ui16_8 &b) noexcept { return a = a << b; }

  v_i16_8 &operator>>=(v_i16_8 &a, const Int_32 count) noexcept { return a = a >> count; }
  v_i16_8 &operator>>=(v_i16_8 &a, const UInt_32 count) noexcept { return a = a >> count; }
  v_i16_8 &operator>>=(v_i16_8 &a, const v_i16_8 &b) noexcept { return a = a >> b; }
  v_i16_8 &operator>>=(v_i16_8 &a, const v_ui16_8 &b) noexcept { return a = a >> b; }
  // clang-format on

  std::ostream &operator<<(std::ostream &stream, const v_i16_8 &v) {
    stream << "{" << v[Zero<ASizeT>()];
    for (auto i = One<ASizeT>(); i < v_i16_8::SIZE; ++i) {
      stream << ", " << v[i];
    }
    return stream << "}";
  }
}
