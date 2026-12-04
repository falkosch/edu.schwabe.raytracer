#pragma once

#include "type.h"

#include "vectorization/v_ui32_3/type.h"

#include <ostream>

namespace vectorization {
  v_f32_3 operator-(const v_f32_3 &v) noexcept;

  v_f32_3 operator~(const v_f32_3 &v) noexcept;

  v_f32_3::VectorBoolType operator!(const v_f32_3 &v) noexcept;

  v_f32_3 operator+(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator+(const v_f32_3 &a, const v_f32_3::ValueType &b) noexcept;

  v_f32_3 operator+(const v_f32_3::ValueType &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator-(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator-(const v_f32_3 &a, const v_f32_3::ValueType &b) noexcept;

  v_f32_3 operator-(const v_f32_3::ValueType &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator*(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator*(const v_f32_3 &a, const v_f32_3::ValueType &b) noexcept;

  v_f32_3 operator*(const v_f32_3::ValueType &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator/(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator/(const v_f32_3 &a, const v_f32_3::ValueType &b) noexcept;

  v_f32_3 operator/(const v_f32_3::ValueType &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator%(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator&(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator|(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator^(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 operator<<(const v_f32_3 &a, Int_32 count) noexcept;
  v_f32_3 operator<<(const v_f32_3 &a, UInt_32 count) noexcept;
  v_f32_3 operator<<(const v_f32_3 &a, const v_i32_3 &b) noexcept;
  v_f32_3 operator<<(const v_f32_3 &a, const v_ui32_3 &b) noexcept;

  v_f32_3 operator>>(const v_f32_3 &a, Int_32 count) noexcept;
  v_f32_3 operator>>(const v_f32_3 &a, UInt_32 count) noexcept;
  v_f32_3 operator>>(const v_f32_3 &a, const v_i32_3 &b) noexcept;
  v_f32_3 operator>>(const v_f32_3 &a, const v_ui32_3 &b) noexcept;

  v_f32_3 &operator+=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator-=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator*=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator/=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator%=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator&=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator|=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator^=(v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 &operator<<=(v_f32_3 &a, Int_32 count) noexcept;
  v_f32_3 &operator<<=(v_f32_3 &a, UInt_32 count) noexcept;
  v_f32_3 &operator<<=(v_f32_3 &a, const v_i32_3 &b) noexcept;
  v_f32_3 &operator<<=(v_f32_3 &a, const v_ui32_3 &b) noexcept;

  v_f32_3 &operator>>=(v_f32_3 &a, Int_32 count) noexcept;
  v_f32_3 &operator>>=(v_f32_3 &a, UInt_32 count) noexcept;
  v_f32_3 &operator>>=(v_f32_3 &a, const v_i32_3 &b) noexcept;
  v_f32_3 &operator>>=(v_f32_3 &a, const v_ui32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator<(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator>(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator<=(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator>=(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator==(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3::VectorBoolType operator!=(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_f32_3 &v);
}
