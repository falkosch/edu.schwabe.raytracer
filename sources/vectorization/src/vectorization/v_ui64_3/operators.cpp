#include "vectorization/v_ui64_3/operators.h"

#include "vectorization/functions/divide_lane.h"
#include "vectorization/v_ui64_3/accessors.h"

#include "vectorization/v_i64_4/type.h"
#include "vectorization/v_ui64_4/operators.h"

namespace vectorization {
  v_ui64_3 operator!(const v_ui64_3 &v) noexcept {
    return (!v_ui64_4(v.components)).components;
  }

  v_ui64_3 operator~(const v_ui64_3 &v) noexcept {
    return (~v_ui64_4(v.components)).components;
  }

  v_ui64_3 operator+(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) + v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator-(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) - v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator*(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) * v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator/(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return v_ui64_3(divideLane(x(a), x(b)), divideLane(y(a), y(b)), divideLane(z(a), z(b)));
  }

  v_ui64_3 operator%(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a - a / b * b;
  }

  v_ui64_3 operator&(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) & v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator|(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) | v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator^(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) ^ v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const Int_32 count) noexcept {
    return (v_ui64_4(a.components) << count).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const UInt_32 count) noexcept {
    return (v_ui64_4(a.components) << count).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const Int_64 count) noexcept {
    return (v_ui64_4(a.components) << count).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const UInt_64 count) noexcept {
    return (v_ui64_4(a.components) << count).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) << v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator<<(const v_ui64_3 &a, const v_i64_3 &b) noexcept {
    return (v_ui64_4(a.components) << v_i64_4(b.components)).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const Int_32 count) noexcept {
    return (v_ui64_4(a.components) >> count).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const UInt_32 count) noexcept {
    return (v_ui64_4(a.components) >> count).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const Int_64 count) noexcept {
    return (v_ui64_4(a.components) >> count).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const UInt_64 count) noexcept {
    return (v_ui64_4(a.components) >> count).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) >> v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator>>(const v_ui64_3 &a, const v_i64_3 &b) noexcept {
    return (v_ui64_4(a.components) >> v_i64_4(b.components)).components;
  }

  v_ui64_3 operator<(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) < v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator>(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) > v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator<=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) <= v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator>=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) >= v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator==(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) == v_ui64_4(b.components)).components;
  }

  v_ui64_3 operator!=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_ui64_4(a.components) != v_ui64_4(b.components)).components;
  }

  v_ui64_3 &operator+=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a + b;
  }

  v_ui64_3 &operator-=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a - b;
  }

  v_ui64_3 &operator*=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a * b;
  }

  v_ui64_3 &operator/=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a / b;
  }

  v_ui64_3 &operator%=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a % b;
  }

  v_ui64_3 &operator&=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a & b;
  }

  v_ui64_3 &operator|=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a | b;
  }

  v_ui64_3 &operator^=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a ^ b;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const Int_32 count) noexcept {
    return a = a << count;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const UInt_32 count) noexcept {
    return a = a << count;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const Int_64 count) noexcept {
    return a = a << count;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const UInt_64 count) noexcept {
    return a = a << count;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a << b;
  }

  v_ui64_3 &operator<<=(v_ui64_3 &a, const v_i64_3 &b) noexcept {
    return a = a << b;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const Int_32 count) noexcept {
    return a = a >> count;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const UInt_32 count) noexcept {
    return a = a >> count;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const Int_64 count) noexcept {
    return a = a >> count;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const UInt_64 count) noexcept {
    return a = a >> count;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a >> b;
  }

  v_ui64_3 &operator>>=(v_ui64_3 &a, const v_i64_3 &b) noexcept {
    return a = a >> b;
  }

  std::ostream &operator<<(std::ostream &stream, const v_ui64_3 &v) {
    return stream << "{" << x(v) << ", " << y(v) << ", " << z(v) << "}";
  }
}
