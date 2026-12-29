#include "vectorization/v_ui32_2/operators.h"

#include "vectorization/v_ui32_2/accessors.h"

#include "vectorization/v_i32_4/type.h"
#include "vectorization/v_ui32_4/operators.h"

namespace vectorization {
  v_ui32_2 operator!(const v_ui32_2 &v) noexcept {
    return (!v_ui32_4(v.components)).components;
  }

  v_ui32_2 operator~(const v_ui32_2 &v) noexcept {
    return (~v_ui32_4(v.components)).components;
  }

  v_ui32_2 operator+(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) + v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator-(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) - v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator*(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) * v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator/(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) / v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator%(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) % v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator&(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) & v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator|(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) | v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator^(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) ^ v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator<<(const v_ui32_2 &a, const Int_32 count) noexcept {
    return (v_ui32_4(a.components) << count).components;
  }

  v_ui32_2 operator<<(const v_ui32_2 &a, const UInt_32 count) noexcept {
    return (v_ui32_4(a.components) << count).components;
  }

  v_ui32_2 operator<<(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) << v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator<<(const v_ui32_2 &a, const v_i32_2 &b) noexcept {
    return (v_ui32_4(a.components) << v_i32_4(b.components)).components;
  }

  v_ui32_2 operator>>(const v_ui32_2 &a, const Int_32 count) noexcept {
    return (v_ui32_4(a.components) >> count).components;
  }

  v_ui32_2 operator>>(const v_ui32_2 &a, const UInt_32 count) noexcept {
    return (v_ui32_4(a.components) >> count).components;
  }

  v_ui32_2 operator>>(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) >> v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator>>(const v_ui32_2 &a, const v_i32_2 &b) noexcept {
    return (v_ui32_4(a.components) >> v_i32_4(b.components)).components;
  }

  v_ui32_2 operator<(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) < v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator>(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) > v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator<=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) <= v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator>=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) >= v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator==(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) == v_ui32_4(b.components)).components;
  }

  v_ui32_2 operator!=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return (v_ui32_4(a.components) != v_ui32_4(b.components)).components;
  }

  v_ui32_2 &operator+=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a + b;
  }

  v_ui32_2 &operator-=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a - b;
  }

  v_ui32_2 &operator*=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a * b;
  }

  v_ui32_2 &operator/=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a / b;
  }

  v_ui32_2 &operator%=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a % b;
  }

  v_ui32_2 &operator&=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a & b;
  }

  v_ui32_2 &operator|=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a | b;
  }

  v_ui32_2 &operator^=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a ^ b;
  }

  v_ui32_2 &operator<<=(v_ui32_2 &a, const Int_32 count) noexcept {
    return a = a << count;
  }

  v_ui32_2 &operator<<=(v_ui32_2 &a, const UInt_32 count) noexcept {
    return a = a << count;
  }

  v_ui32_2 &operator<<=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a << b;
  }

  v_ui32_2 &operator<<=(v_ui32_2 &a, const v_i32_2 &b) noexcept {
    return a = a << b;
  }

  v_ui32_2 &operator>>=(v_ui32_2 &a, const Int_32 count) noexcept {
    return a = a >> count;
  }

  v_ui32_2 &operator>>=(v_ui32_2 &a, const UInt_32 count) noexcept {
    return a = a >> count;
  }

  v_ui32_2 &operator>>=(v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return a = a >> b;
  }

  v_ui32_2 &operator>>=(v_ui32_2 &a, const v_i32_2 &b) noexcept {
    return a = a >> b;
  }

  std::ostream &operator<<(std::ostream &stream, const v_ui32_2 &v) {
    return stream << "{" << x(v) << ", " << y(v) << "}";
  }
}
