#include "vectorization/v_f64_3/operators.h"

#include "vectorization/v_f64_3/accessors.h"

#include "vectorization/v_f64_4/constants.h"
#include "vectorization/v_f64_4/functions.h"
#include "vectorization/v_f64_4/operators.h"
#include "vectorization/v_i64_4/type.h"
#include "vectorization/v_ui64_4/type.h"

namespace vectorization {
  v_f64_3 operator-(const v_f64_3 &v) noexcept {
    return (-v_f64_4(v.components)).components;
  }

  v_f64_3 operator~(const v_f64_3 &v) noexcept {
    return (~v_f64_4(v.components)).components;
  }

  v_f64_3::VectorBoolType operator!(const v_f64_3 &v) noexcept {
    return (!v_f64_4(v.components)).components;
  }

  v_f64_3 operator+(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) + v_f64_4(b.components)).components;
  }

  v_f64_3 operator+(const v_f64_3 &a, const v_f64_3::ValueType &b) noexcept {
    return (v_f64_4(a.components) + b).components;
  }

  v_f64_3 operator+(const v_f64_3::ValueType &a, const v_f64_3 &b) noexcept {
    return (a + v_f64_4(b.components)).components;
  }

  v_f64_3 operator-(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) - v_f64_4(b.components)).components;
  }

  v_f64_3 operator-(const v_f64_3 &a, const v_f64_3::ValueType &b) noexcept {
    return (v_f64_4(a.components) - b).components;
  }

  v_f64_3 operator-(const v_f64_3::ValueType &a, const v_f64_3 &b) noexcept {
    return (a - v_f64_4(b.components)).components;
  }

  v_f64_3 operator*(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) * v_f64_4(b.components)).components;
  }

  v_f64_3 operator*(const v_f64_3 &a, const v_f64_3::ValueType &b) noexcept {
    return (v_f64_4(a.components) * b).components;
  }

  v_f64_3 operator*(const v_f64_3::ValueType &a, const v_f64_3 &b) noexcept {
    return (a * v_f64_4(b.components)).components;
  }

  v_f64_3 operator/(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) / v_f64_4(b.components)).components;
  }

  v_f64_3 operator/(const v_f64_3 &a, const v_f64_3::ValueType &b) noexcept {
    return (v_f64_4(a.components) / b).components;
  }

  v_f64_3 operator/(const v_f64_3::ValueType &a, const v_f64_3 &b) noexcept {
    return (a / v_f64_4(b.components)).components;
  }

  v_f64_3 operator%(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) % v_f64_4(b.components)).components;
  }

  v_f64_3 operator&(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) & v_f64_4(b.components)).components;
  }

  v_f64_3 operator|(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) | v_f64_4(b.components)).components;
  }

  v_f64_3 operator^(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) ^ v_f64_4(b.components)).components;
  }

  v_f64_3 operator<<(const v_f64_3 &a, const Int_64 count) noexcept {
    return (v_f64_4(a.components) << count).components;
  }

  v_f64_3 operator<<(const v_f64_3 &a, const UInt_64 count) noexcept {
    return (v_f64_4(a.components) << count).components;
  }

  v_f64_3 operator<<(const v_f64_3 &a, const v_i64_3 &b) noexcept {
    return (v_f64_4(a.components) << v_i64_4(b.components)).components;
  }

  v_f64_3 operator<<(const v_f64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_f64_4(a.components) << v_ui64_4(b.components)).components;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const Int_64 count) noexcept {
    return (v_f64_4(a.components) >> count).components;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const UInt_64 count) noexcept {
    return (v_f64_4(a.components) >> count).components;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const v_i64_3 &b) noexcept {
    return (v_f64_4(a.components) >> v_i64_4(b.components)).components;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const v_ui64_3 &b) noexcept {
    return (v_f64_4(a.components) >> v_ui64_4(b.components)).components;
  }

  v_f64_3 &operator+=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a + b;
  }

  v_f64_3 &operator-=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a - b;
  }

  v_f64_3 &operator*=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a * b;
  }

  v_f64_3 &operator/=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a / b;
  }

  v_f64_3 &operator%=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a % b;
  }

  v_f64_3 &operator&=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a & b;
  }

  v_f64_3 &operator|=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a | b;
  }

  v_f64_3 &operator^=(v_f64_3 &a, const v_f64_3 &b) noexcept {
    return a = a ^ b;
  }

  v_f64_3 &operator<<=(v_f64_3 &a, const Int_64 count) noexcept {
    return a = a << count;
  }
  v_f64_3 &operator<<=(v_f64_3 &a, const UInt_64 count) noexcept {
    return a = a << count;
  }
  v_f64_3 &operator<<=(v_f64_3 &a, const v_i64_3 &b) noexcept {
    return a = a << b;
  }
  v_f64_3 &operator<<=(v_f64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a << b;
  }

  v_f64_3 &operator>>=(v_f64_3 &a, const Int_64 count) noexcept {
    return a = a >> count;
  }
  v_f64_3 &operator>>=(v_f64_3 &a, const UInt_64 count) noexcept {
    return a = a >> count;
  }
  v_f64_3 &operator>>=(v_f64_3 &a, const v_i64_3 &b) noexcept {
    return a = a >> b;
  }
  v_f64_3 &operator>>=(v_f64_3 &a, const v_ui64_3 &b) noexcept {
    return a = a >> b;
  }

  v_f64_3::VectorBoolType operator<(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) < v_f64_4(b.components)).components;
  }

  v_f64_3::VectorBoolType operator>(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) > v_f64_4(b.components)).components;
  }

  v_f64_3::VectorBoolType operator<=(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) <= v_f64_4(b.components)).components;
  }

  v_f64_3::VectorBoolType operator>=(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) >= v_f64_4(b.components)).components;
  }

  v_f64_3::VectorBoolType operator==(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) == v_f64_4(b.components)).components;
  }

  v_f64_3::VectorBoolType operator!=(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return (v_f64_4(a.components) != v_f64_4(b.components)).components;
  }

  std::ostream &operator<<(std::ostream &stream, const v_f64_3 &v) {
    return stream << "{" << x(v) << ", " << y(v) << ", " << z(v) << "}";
  }

  v_f64_3 operator<<(const v_f64_3 &a, const Int_32 count) noexcept {
    return a << static_cast<Int_64>(count);
  }

  v_f64_3 &operator<<=(v_f64_3 &a, const Int_32 count) noexcept {
    return a = a << count;
  }

  v_f64_3 operator<<(const v_f64_3 &a, const UInt_32 count) noexcept {
    return a << static_cast<UInt_64>(count);
  }

  v_f64_3 &operator<<=(v_f64_3 &a, const UInt_32 count) noexcept {
    return a = a << count;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const Int_32 count) noexcept {
    return a >> static_cast<Int_64>(count);
  }

  v_f64_3 &operator>>=(v_f64_3 &a, const Int_32 count) noexcept {
    return a = a >> count;
  }

  v_f64_3 operator>>(const v_f64_3 &a, const UInt_32 count) noexcept {
    return a >> static_cast<UInt_64>(count);
  }

  v_f64_3 &operator>>=(v_f64_3 &a, const UInt_32 count) noexcept {
    return a = a >> count;
  }
}
