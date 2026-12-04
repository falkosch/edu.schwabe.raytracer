#pragma once

#include "type.h"

#include "vectorization/v_i32_2/type.h"

#include <ostream>

// x / 0 and x % 0 behave like the scalar operators (the upper lanes are never divided); the others wrap around.
namespace vectorization {
  v_ui32_2 operator!(const v_ui32_2 &v) noexcept;

  v_ui32_2 operator~(const v_ui32_2 &v) noexcept;

  v_ui32_2 operator+(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator-(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator*(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator/(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator%(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator&(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator|(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator^(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator<<(const v_ui32_2 &a, const Int_32 count) noexcept;

  v_ui32_2 operator<<(const v_ui32_2 &a, const UInt_32 count) noexcept;

  v_ui32_2 operator<<(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator<<(const v_ui32_2 &a, const v_i32_2 &b) noexcept;

  v_ui32_2 operator>>(const v_ui32_2 &a, const Int_32 count) noexcept;

  v_ui32_2 operator>>(const v_ui32_2 &a, const UInt_32 count) noexcept;

  v_ui32_2 operator>>(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator>>(const v_ui32_2 &a, const v_i32_2 &b) noexcept;

  v_ui32_2 operator<(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator>(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator<=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator>=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator==(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 operator!=(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator+=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator-=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator*=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator/=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator%=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator&=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator|=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator^=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator<<=(v_ui32_2 &a, const Int_32 count) noexcept;

  v_ui32_2 &operator<<=(v_ui32_2 &a, const UInt_32 count) noexcept;

  v_ui32_2 &operator<<=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator<<=(v_ui32_2 &a, const v_i32_2 &b) noexcept;

  v_ui32_2 &operator>>=(v_ui32_2 &a, const Int_32 count) noexcept;

  v_ui32_2 &operator>>=(v_ui32_2 &a, const UInt_32 count) noexcept;

  v_ui32_2 &operator>>=(v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  v_ui32_2 &operator>>=(v_ui32_2 &a, const v_i32_2 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_ui32_2 &v);
}
