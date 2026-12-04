#pragma once

#include "type.h"

#include "vectorization/v_i8_32/type.h"

#include <ostream>

namespace vectorization {
  v_ui8_32 operator!(const v_ui8_32 &v) noexcept;

  v_ui8_32 operator~(const v_ui8_32 &v) noexcept;

  v_ui8_32 operator+(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator-(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator*(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  // Truncates towards zero; a lane divided by 0 is 0, its remainder the dividend
  v_ui8_32 operator/(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator%(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator&(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator|(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator^(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator<<(const v_ui8_32 &a, Int_32 count) noexcept;
  v_ui8_32 operator<<(const v_ui8_32 &a, UInt_32 count) noexcept;
  v_ui8_32 operator<<(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 operator<<(const v_ui8_32 &a, const v_i8_32 &b) noexcept;

  v_ui8_32 operator>>(const v_ui8_32 &a, Int_32 count) noexcept;
  v_ui8_32 operator>>(const v_ui8_32 &a, UInt_32 count) noexcept;
  v_ui8_32 operator>>(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 operator>>(const v_ui8_32 &a, const v_i8_32 &b) noexcept;

  v_ui8_32 operator<(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator>(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator<=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator>=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator==(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 operator!=(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator+=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator-=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator*=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator/=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator%=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator&=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator|=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator^=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 &operator<<=(v_ui8_32 &a, Int_32 count) noexcept;
  v_ui8_32 &operator<<=(v_ui8_32 &a, UInt_32 count) noexcept;
  v_ui8_32 &operator<<=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 &operator<<=(v_ui8_32 &a, const v_i8_32 &b) noexcept;

  v_ui8_32 &operator>>=(v_ui8_32 &a, Int_32 count) noexcept;
  v_ui8_32 &operator>>=(v_ui8_32 &a, UInt_32 count) noexcept;
  v_ui8_32 &operator>>=(v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 &operator>>=(v_ui8_32 &a, const v_i8_32 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_ui8_32 &v);
}
