#include "vectorization/v_i64_2.h"

#include "vectorization/functions/divide_lane.h"
#include "vectorization/functions/bitwise.h"
#include "vectorization/functions/shift.h"
#include "vectorization/v_ui64_2/type.h"

namespace vectorization {
  v_i64_2 operator-(const v_i64_2 &vector) noexcept {
    return _mm_sub_epi64(_mm_setzero_si128(), vector.components);
  }

  v_i64_2 operator!(const v_i64_2 &vector) noexcept {
    return _mm_cmpeq_epi64(Zero<v_i64_2::PackedType>(), vector.components);
  }

  v_i64_2 operator~(const v_i64_2 &vector) noexcept {
    return bitwiseNot(vector.components);
  }

  v_i64_2 operator+(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return _mm_add_epi64(a.components, b.components);
  }

  v_i64_2 operator-(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return _mm_sub_epi64(a.components, b.components);
  }

  v_i64_2 operator*(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    // Two scalar multiplications: 1.8 cycles per call, the three of multiply64's 32-bit halves 2.1 (with four lanes
    // these take a third of the scalar ones' time)
    // Multiplying unsigned makes overflow wrap around instead of being undefined
    const auto product = [](const Int_64 p, const Int_64 q) noexcept {
      return static_cast<Int_64>(static_cast<UInt_64>(p) * static_cast<UInt_64>(q));
    };
    return v_i64_2(product(x(a), x(b)), product(y(a), y(b)));
  }

  v_i64_2 operator/(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return v_i64_2(divideLane(x(a), x(b)), divideLane(y(a), y(b)));
  }

  v_i64_2 operator%(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a - a / b * b;
  }

  v_i64_2 operator&(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return bitwiseAnd(a.components, b.components);
  }

  v_i64_2 operator|(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return bitwiseOr(a.components, b.components);
  }

  v_i64_2 operator^(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return bitwiseXor(a.components, b.components);
  }

  v_i64_2 operator<<(const v_i64_2 &a, const Int_64 count) noexcept {
    return shiftLeft64(a.components, count);
  }

  v_i64_2 operator<<(const v_i64_2 &a, const UInt_64 count) noexcept {
    return shiftLeft64(a.components, count);
  }

  v_i64_2 operator<<(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return shiftLeft64(a.components, b.components);
  }

  v_i64_2 operator<<(const v_i64_2 &a, const v_ui64_2 &b) noexcept {
    return shiftLeft64(a.components, b.components);
  }

  v_i64_2 operator>>(const v_i64_2 &a, const Int_64 count) noexcept {
    return shiftRightArithmetic64(a.components, count);
  }

  v_i64_2 operator>>(const v_i64_2 &a, const UInt_64 count) noexcept {
    return shiftRightArithmetic64(a.components, count);
  }

  v_i64_2 operator>>(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return shiftRightArithmetic64(a.components, b.components);
  }

  v_i64_2 operator>>(const v_i64_2 &a, const v_ui64_2 &b) noexcept {
    return shiftRightArithmetic64(a.components, b.components);
  }

  v_i64_2 operator<(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return !(a >= b);
  }

  v_i64_2 operator>(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return _mm_cmpgt_epi64(a.components, b.components);
  }

  v_i64_2 operator<=(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return !(a > b);
  }

  v_i64_2 operator>=(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    const auto greater = a > b;
    const auto equal = a == b;
    return greater | equal;
  }

  v_i64_2 operator==(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return _mm_cmpeq_epi64(a.components, b.components);
  }

  v_i64_2 operator!=(const v_i64_2 &a, const v_i64_2 &b) noexcept {
    return !(a == b);
  }

  v_i64_2 &operator+=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a + b;
  }

  v_i64_2 &operator-=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a - b;
  }

  v_i64_2 &operator*=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a * b;
  }

  v_i64_2 &operator/=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a / b;
  }

  v_i64_2 &operator%=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a % b;
  }

  v_i64_2 &operator&=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a & b;
  }

  v_i64_2 &operator|=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a | b;
  }

  v_i64_2 &operator^=(v_i64_2 &a, const v_i64_2 &b) noexcept {
    return a = a ^ b;
  }

  v_i64_2 &operator<<=(v_i64_2 &a, const Int_64 count) noexcept { return a = a << count; }
  v_i64_2 &operator<<=(v_i64_2 &a, const UInt_64 count) noexcept { return a = a << count; }
  v_i64_2 &operator<<=(v_i64_2 &a, const v_i64_2 &b) noexcept { return a = a << b; }
  v_i64_2 &operator<<=(v_i64_2 &a, const v_ui64_2 &b) noexcept { return a = a << b; }

  v_i64_2 &operator>>=(v_i64_2 &a, const Int_64 count) noexcept { return a = a >> count; }
  v_i64_2 &operator>>=(v_i64_2 &a, const UInt_64 count) noexcept { return a = a >> count; }
  v_i64_2 &operator>>=(v_i64_2 &a, const v_i64_2 &b) noexcept { return a = a >> b; }
  v_i64_2 &operator>>=(v_i64_2 &a, const v_ui64_2 &b) noexcept { return a = a >> b; }
}
