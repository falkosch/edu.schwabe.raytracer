#pragma once

#include "type.h"

#include <ostream>

namespace vectorization {
  v_f64_8 operator-(const v_f64_8 &v) noexcept;

  v_f64_8 operator~(const v_f64_8 &v) noexcept;

  v_f64_8::VectorBoolType operator!(const v_f64_8 &v) noexcept;

  v_f64_8 operator+(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator+(const v_f64_8 &a, v_f64_8::ValueType b) noexcept;

  v_f64_8 operator+(v_f64_8::ValueType a, const v_f64_8 &b) noexcept;

  v_f64_8 operator-(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator-(const v_f64_8 &a, v_f64_8::ValueType b) noexcept;

  v_f64_8 operator-(v_f64_8::ValueType a, const v_f64_8 &b) noexcept;

  v_f64_8 operator*(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator*(const v_f64_8 &a, v_f64_8::ValueType b) noexcept;

  v_f64_8 operator*(v_f64_8::ValueType a, const v_f64_8 &b) noexcept;

  v_f64_8 operator/(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator/(const v_f64_8 &a, v_f64_8::ValueType b) noexcept;

  v_f64_8 operator/(v_f64_8::ValueType a, const v_f64_8 &b) noexcept;

  v_f64_8 operator%(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator&(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator|(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator^(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 operator<<(const v_f64_8 &a, Int_64 count) noexcept;

  v_f64_8 operator<<(const v_f64_8 &a, UInt_64 count) noexcept;

  v_f64_8 operator<<(const v_f64_8 &a, const v_i64_8 &b) noexcept;

  v_f64_8 operator>>(const v_f64_8 &a, Int_64 count) noexcept;

  v_f64_8 operator>>(const v_f64_8 &a, UInt_64 count) noexcept;

  v_f64_8 operator>>(const v_f64_8 &a, const v_i64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator<(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator>(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator<=(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator>=(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator==(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8::VectorBoolType operator!=(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 &operator+=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator-=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator*=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator/=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator%=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator&=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator|=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator^=(v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 &operator<<=(v_f64_8 &a, Int_64 count) noexcept;
  v_f64_8 &operator<<=(v_f64_8 &a, UInt_64 count) noexcept;
  v_f64_8 &operator<<=(v_f64_8 &a, const v_i64_8 &b) noexcept;
  v_f64_8 &operator>>=(v_f64_8 &a, Int_64 count) noexcept;
  v_f64_8 &operator>>=(v_f64_8 &a, UInt_64 count) noexcept;
  v_f64_8 &operator>>=(v_f64_8 &a, const v_i64_8 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_f64_8 &v);
}
