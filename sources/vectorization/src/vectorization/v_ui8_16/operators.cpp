#include "vectorization/v_ui8_16/operators.h"

#include "vectorization/v_ui8_16/constants.h"

#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/divide.h"
#include "vectorization/functions/multiply.h"
#include "vectorization/functions/shift.h"

namespace vectorization {
  v_ui8_16 operator!(const v_ui8_16 &v) noexcept {
    return _mm_cmpeq_epi8(v.components, Zero<v_ui8_16::PackedType>());
  }

  v_ui8_16 operator~(const v_ui8_16 &v) noexcept {
    return bitwiseNot(v.components);
  }

  v_ui8_16 operator+(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return _mm_add_epi8(a.components, b.components);
  }

  v_ui8_16 operator-(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return _mm_sub_epi8(a.components, b.components);
  }

  v_ui8_16 operator*(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return multiply8(a.components, b.components);
  }

  v_ui8_16 operator/(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return divideUnsigned8(a.components, b.components);
  }

  v_ui8_16 operator%(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return a - a / b * b;
  }

  v_ui8_16 operator&(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return bitwiseAnd(a.components, b.components);
  }

  v_ui8_16 operator|(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return bitwiseOr(a.components, b.components);
  }

  v_ui8_16 operator^(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return bitwiseXor(a.components, b.components);
  }

  v_ui8_16 operator<<(const v_ui8_16 &a, const Int_32 count) noexcept {
    return shiftLeft8(a.components, count);
  }

  v_ui8_16 operator<<(const v_ui8_16 &a, const UInt_32 count) noexcept {
    return shiftLeft8(a.components, count);
  }

  v_ui8_16 operator<<(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return shiftLeft8(a.components, b.components);
  }

  v_ui8_16 operator<<(const v_ui8_16 &a, const v_i8_16 &b) noexcept {
    return shiftLeft8(a.components, b.components);
  }

  v_ui8_16 operator>>(const v_ui8_16 &a, const Int_32 count) noexcept {
    return shiftRightLogical8(a.components, count);
  }

  v_ui8_16 operator>>(const v_ui8_16 &a, const UInt_32 count) noexcept {
    return shiftRightLogical8(a.components, count);
  }

  v_ui8_16 operator>>(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return shiftRightLogical8(a.components, b.components);
  }

  v_ui8_16 operator>>(const v_ui8_16 &a, const v_i8_16 &b) noexcept {
    return shiftRightLogical8(a.components, b.components);
  }

  // There are no unsigned comparisons, but unsigned minima and maxima
  v_ui8_16 operator<=(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return _mm_cmpeq_epi8(a.components, _mm_min_epu8(a.components, b.components));
  }

  v_ui8_16 operator>=(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return _mm_cmpeq_epi8(a.components, _mm_max_epu8(a.components, b.components));
  }

  v_ui8_16 operator<(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return ~(a >= b);
  }

  v_ui8_16 operator>(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return ~(a <= b);
  }

  v_ui8_16 operator==(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return _mm_cmpeq_epi8(a.components, b.components);
  }

  v_ui8_16 operator!=(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return ~(a == b);
  }

  // clang-format off
  v_ui8_16 &operator+=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a + b; }
  v_ui8_16 &operator-=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a - b; }
  v_ui8_16 &operator*=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a * b; }
  v_ui8_16 &operator/=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a / b; }
  v_ui8_16 &operator%=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a % b; }
  v_ui8_16 &operator&=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a & b; }
  v_ui8_16 &operator|=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a | b; }
  v_ui8_16 &operator^=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a ^ b; }

  v_ui8_16 &operator<<=(v_ui8_16 &a, const Int_32 count) noexcept { return a = a << count; }
  v_ui8_16 &operator<<=(v_ui8_16 &a, const UInt_32 count) noexcept { return a = a << count; }
  v_ui8_16 &operator<<=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a << b; }
  v_ui8_16 &operator<<=(v_ui8_16 &a, const v_i8_16 &b) noexcept { return a = a << b; }

  v_ui8_16 &operator>>=(v_ui8_16 &a, const Int_32 count) noexcept { return a = a >> count; }
  v_ui8_16 &operator>>=(v_ui8_16 &a, const UInt_32 count) noexcept { return a = a >> count; }
  v_ui8_16 &operator>>=(v_ui8_16 &a, const v_ui8_16 &b) noexcept { return a = a >> b; }
  v_ui8_16 &operator>>=(v_ui8_16 &a, const v_i8_16 &b) noexcept { return a = a >> b; }
  // clang-format on

  std::ostream &operator<<(std::ostream &stream, const v_ui8_16 &v) {
    // the plus promotes to int, as 8-bit integers are characters to a stream
    stream << "{" << +v[Zero<ASizeT>()];
    for (auto i = One<ASizeT>(); i < v_ui8_16::SIZE; ++i) {
      stream << ", " << +v[i];
    }
    return stream << "}";
  }
}
