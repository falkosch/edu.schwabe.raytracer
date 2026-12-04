#pragma once

#include "type.h"

#include "vectorization/v_i16_16/type.h"

#include <ostream>

namespace vectorization {
  v_ui16_16 operator!(const v_ui16_16 &v) noexcept;

  v_ui16_16 operator~(const v_ui16_16 &v) noexcept;

  v_ui16_16 operator+(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator-(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator*(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  // Truncates towards zero; a lane divided by 0 is 0, its remainder the dividend
  v_ui16_16 operator/(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator%(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator&(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator|(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator^(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator<<(const v_ui16_16 &a, Int_32 count) noexcept;
  v_ui16_16 operator<<(const v_ui16_16 &a, UInt_32 count) noexcept;
  v_ui16_16 operator<<(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;
  v_ui16_16 operator<<(const v_ui16_16 &a, const v_i16_16 &b) noexcept;

  v_ui16_16 operator>>(const v_ui16_16 &a, Int_32 count) noexcept;
  v_ui16_16 operator>>(const v_ui16_16 &a, UInt_32 count) noexcept;
  v_ui16_16 operator>>(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;
  v_ui16_16 operator>>(const v_ui16_16 &a, const v_i16_16 &b) noexcept;

  v_ui16_16 operator<(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator>(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator<=(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator>=(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator==(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 operator!=(const v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator+=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator-=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator*=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator/=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator%=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator&=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator|=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator^=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;

  v_ui16_16 &operator<<=(v_ui16_16 &a, Int_32 count) noexcept;
  v_ui16_16 &operator<<=(v_ui16_16 &a, UInt_32 count) noexcept;
  v_ui16_16 &operator<<=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;
  v_ui16_16 &operator<<=(v_ui16_16 &a, const v_i16_16 &b) noexcept;

  v_ui16_16 &operator>>=(v_ui16_16 &a, Int_32 count) noexcept;
  v_ui16_16 &operator>>=(v_ui16_16 &a, UInt_32 count) noexcept;
  v_ui16_16 &operator>>=(v_ui16_16 &a, const v_ui16_16 &b) noexcept;
  v_ui16_16 &operator>>=(v_ui16_16 &a, const v_i16_16 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_ui16_16 &v);
}
