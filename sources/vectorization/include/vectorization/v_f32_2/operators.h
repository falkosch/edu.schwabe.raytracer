#pragma once

#include "type.h"

#include "vectorization/v_ui32_2/type.h"

#include <ostream>

namespace vectorization {
  v_f32_2 operator-(const v_f32_2 &v) noexcept;

  v_f32_2 operator~(const v_f32_2 &v) noexcept;

  v_f32_2::VectorBoolType operator!(const v_f32_2 &v) noexcept;

  v_f32_2 operator+(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator+(const v_f32_2 &a, const v_f32_2::ValueType &b) noexcept;

  v_f32_2 operator+(const v_f32_2::ValueType &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator-(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator-(const v_f32_2 &a, const v_f32_2::ValueType &b) noexcept;

  v_f32_2 operator-(const v_f32_2::ValueType &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator*(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator*(const v_f32_2 &a, const v_f32_2::ValueType &b) noexcept;

  v_f32_2 operator*(const v_f32_2::ValueType &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator/(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator/(const v_f32_2 &a, const v_f32_2::ValueType &b) noexcept;

  v_f32_2 operator/(const v_f32_2::ValueType &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator%(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator&(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator|(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator^(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 operator<<(const v_f32_2 &a, Int_32 count) noexcept;
  v_f32_2 operator<<(const v_f32_2 &a, UInt_32 count) noexcept;
  v_f32_2 operator<<(const v_f32_2 &a, const v_i32_2 &b) noexcept;
  v_f32_2 operator<<(const v_f32_2 &a, const v_ui32_2 &b) noexcept;

  v_f32_2 operator>>(const v_f32_2 &a, Int_32 count) noexcept;
  v_f32_2 operator>>(const v_f32_2 &a, UInt_32 count) noexcept;
  v_f32_2 operator>>(const v_f32_2 &a, const v_i32_2 &b) noexcept;
  v_f32_2 operator>>(const v_f32_2 &a, const v_ui32_2 &b) noexcept;

  v_f32_2 &operator+=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator-=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator*=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator/=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator%=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator&=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator|=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator^=(v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 &operator<<=(v_f32_2 &a, Int_32 count) noexcept;
  v_f32_2 &operator<<=(v_f32_2 &a, UInt_32 count) noexcept;
  v_f32_2 &operator<<=(v_f32_2 &a, const v_i32_2 &b) noexcept;
  v_f32_2 &operator<<=(v_f32_2 &a, const v_ui32_2 &b) noexcept;

  v_f32_2 &operator>>=(v_f32_2 &a, Int_32 count) noexcept;
  v_f32_2 &operator>>=(v_f32_2 &a, UInt_32 count) noexcept;
  v_f32_2 &operator>>=(v_f32_2 &a, const v_i32_2 &b) noexcept;
  v_f32_2 &operator>>=(v_f32_2 &a, const v_ui32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator<(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator>(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator<=(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator>=(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator==(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2::VectorBoolType operator!=(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_f32_2 &v);
}
