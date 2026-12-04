#include "vectorization/v_f64_8/operators.h"

#include "vectorization/v_f64_8/accessors.h"

#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_i64_8/accessors.h"

namespace vectorization {
  v_f64_8 operator-(const v_f64_8 &v) noexcept {
    return v_f64_8(-lowerHalf(v), -upperHalf(v));
  }

  v_f64_8 operator~(const v_f64_8 &v) noexcept {
    return v_f64_8(~lowerHalf(v), ~upperHalf(v));
  }

  v_f64_8::VectorBoolType operator!(const v_f64_8 &v) noexcept {
    return v_i64_8(!lowerHalf(v), !upperHalf(v));
  }

  v_f64_8 operator+(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) + lowerHalf(b), upperHalf(a) + upperHalf(b));
  }

  v_f64_8 operator+(const v_f64_8 &a, const v_f64_8::ValueType b) noexcept {
    return a + v_f64_8(b);
  }

  v_f64_8 operator+(const v_f64_8::ValueType a, const v_f64_8 &b) noexcept {
    return v_f64_8(a) + b;
  }

  v_f64_8 operator-(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) - lowerHalf(b), upperHalf(a) - upperHalf(b));
  }

  v_f64_8 operator-(const v_f64_8 &a, const v_f64_8::ValueType b) noexcept {
    return a - v_f64_8(b);
  }

  v_f64_8 operator-(const v_f64_8::ValueType a, const v_f64_8 &b) noexcept {
    return v_f64_8(a) - b;
  }

  v_f64_8 operator*(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) * lowerHalf(b), upperHalf(a) * upperHalf(b));
  }

  v_f64_8 operator*(const v_f64_8 &a, const v_f64_8::ValueType b) noexcept {
    return a * v_f64_8(b);
  }

  v_f64_8 operator*(const v_f64_8::ValueType a, const v_f64_8 &b) noexcept {
    return v_f64_8(a) * b;
  }

  v_f64_8 operator/(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) / lowerHalf(b), upperHalf(a) / upperHalf(b));
  }

  v_f64_8 operator/(const v_f64_8 &a, const v_f64_8::ValueType b) noexcept {
    return a / v_f64_8(b);
  }

  v_f64_8 operator/(const v_f64_8::ValueType a, const v_f64_8 &b) noexcept {
    return v_f64_8(a) / b;
  }

  v_f64_8 operator%(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) % lowerHalf(b), upperHalf(a) % upperHalf(b));
  }

  v_f64_8 operator&(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) & lowerHalf(b), upperHalf(a) & upperHalf(b));
  }

  v_f64_8 operator|(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) | lowerHalf(b), upperHalf(a) | upperHalf(b));
  }

  v_f64_8 operator^(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) ^ lowerHalf(b), upperHalf(a) ^ upperHalf(b));
  }

  v_f64_8 operator<<(const v_f64_8 &a, const Int_64 count) noexcept {
    return v_f64_8(lowerHalf(a) << count, upperHalf(a) << count);
  }

  v_f64_8 operator<<(const v_f64_8 &a, const UInt_64 count) noexcept {
    return v_f64_8(lowerHalf(a) << count, upperHalf(a) << count);
  }

  v_f64_8 operator<<(const v_f64_8 &a, const v_i64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) << lowerHalf(b), upperHalf(a) << upperHalf(b));
  }

  v_f64_8 operator>>(const v_f64_8 &a, const Int_64 count) noexcept {
    return v_f64_8(lowerHalf(a) >> count, upperHalf(a) >> count);
  }

  v_f64_8 operator>>(const v_f64_8 &a, const UInt_64 count) noexcept {
    return v_f64_8(lowerHalf(a) >> count, upperHalf(a) >> count);
  }

  v_f64_8 operator>>(const v_f64_8 &a, const v_i64_8 &b) noexcept {
    return v_f64_8(lowerHalf(a) >> lowerHalf(b), upperHalf(a) >> upperHalf(b));
  }

  v_f64_8::VectorBoolType operator<(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) < lowerHalf(b), upperHalf(a) < upperHalf(b));
  }

  v_f64_8::VectorBoolType operator>(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) > lowerHalf(b), upperHalf(a) > upperHalf(b));
  }

  v_f64_8::VectorBoolType operator<=(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) <= lowerHalf(b), upperHalf(a) <= upperHalf(b));
  }

  v_f64_8::VectorBoolType operator>=(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) >= lowerHalf(b), upperHalf(a) >= upperHalf(b));
  }

  v_f64_8::VectorBoolType operator==(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) == lowerHalf(b), upperHalf(a) == upperHalf(b));
  }

  v_f64_8::VectorBoolType operator!=(const v_f64_8 &a, const v_f64_8 &b) noexcept {
    return v_i64_8(lowerHalf(a) != lowerHalf(b), upperHalf(a) != upperHalf(b));
  }

  // clang-format off
  v_f64_8 &operator+=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a + b; }
  v_f64_8 &operator-=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a - b; }
  v_f64_8 &operator*=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a * b; }
  v_f64_8 &operator/=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a / b; }
  v_f64_8 &operator%=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a % b; }
  v_f64_8 &operator&=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a & b; }
  v_f64_8 &operator|=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a | b; }
  v_f64_8 &operator^=(v_f64_8 &a, const v_f64_8 &b) noexcept { return a = a ^ b; }
  v_f64_8 &operator<<=(v_f64_8 &a, const Int_64 count) noexcept { return a = a << count; }
  v_f64_8 &operator<<=(v_f64_8 &a, const UInt_64 count) noexcept { return a = a << count; }
  v_f64_8 &operator<<=(v_f64_8 &a, const v_i64_8 &b) noexcept { return a = a << b; }
  v_f64_8 &operator>>=(v_f64_8 &a, const Int_64 count) noexcept { return a = a >> count; }
  v_f64_8 &operator>>=(v_f64_8 &a, const UInt_64 count) noexcept { return a = a >> count; }
  v_f64_8 &operator>>=(v_f64_8 &a, const v_i64_8 &b) noexcept { return a = a >> b; }
  // clang-format on

  std::ostream &operator<<(std::ostream &stream, const v_f64_8 &v) {
    return stream << "{" << x1(v) << ", " << x2(v) << ", " << x3(v) << ", " << x4(v) << ", " << x5(v) << ", " << x6(v)
                  << ", " << x7(v) << ", " << x8(v) << "}";
  }
}
