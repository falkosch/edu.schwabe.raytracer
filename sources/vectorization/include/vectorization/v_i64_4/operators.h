#pragma once

#include "type.h"

#include "vectorization/v_ui64_4/type.h"

#include <ostream>

namespace vectorization {

  v_i64_4 operator-(const v_i64_4 &v) noexcept;

  v_i64_4 operator!(const v_i64_4 &v) noexcept;

  v_i64_4 operator~(const v_i64_4 &v) noexcept;

  v_i64_4 operator+(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator-(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  // Wraps around on overflow
  v_i64_4 operator*(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  // lane by lane: there are no vector instructions for integer division
  v_i64_4 operator/(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 operator%(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator&(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator|(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator^(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator<<(const v_i64_4 &a, Int_32 count) noexcept;
  v_i64_4 operator<<(const v_i64_4 &a, UInt_32 count) noexcept;
  v_i64_4 operator<<(const v_i64_4 &a, Int_64 count) noexcept;
  v_i64_4 operator<<(const v_i64_4 &a, UInt_64 count) noexcept;
  v_i64_4 operator<<(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 operator<<(const v_i64_4 &a, const v_ui64_4 &b) noexcept;

  v_i64_4 operator>>(const v_i64_4 &a, Int_32 count) noexcept;
  v_i64_4 operator>>(const v_i64_4 &a, UInt_32 count) noexcept;
  v_i64_4 operator>>(const v_i64_4 &a, Int_64 count) noexcept;
  v_i64_4 operator>>(const v_i64_4 &a, UInt_64 count) noexcept;
  v_i64_4 operator>>(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 operator>>(const v_i64_4 &a, const v_ui64_4 &b) noexcept;

  v_i64_4 operator<(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator>(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 operator<=(const v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 operator>=(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator==(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 operator!=(const v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator+=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator-=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator*=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator/=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator%=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator&=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator|=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator^=(v_i64_4 &a, const v_i64_4 &b) noexcept;

  v_i64_4 &operator<<=(v_i64_4 &a, Int_32 count) noexcept;
  v_i64_4 &operator<<=(v_i64_4 &a, UInt_32 count) noexcept;
  v_i64_4 &operator<<=(v_i64_4 &a, Int_64 count) noexcept;
  v_i64_4 &operator<<=(v_i64_4 &a, UInt_64 count) noexcept;
  v_i64_4 &operator<<=(v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 &operator<<=(v_i64_4 &a, const v_ui64_4 &b) noexcept;

  v_i64_4 &operator>>=(v_i64_4 &a, Int_32 count) noexcept;
  v_i64_4 &operator>>=(v_i64_4 &a, UInt_32 count) noexcept;
  v_i64_4 &operator>>=(v_i64_4 &a, Int_64 count) noexcept;
  v_i64_4 &operator>>=(v_i64_4 &a, UInt_64 count) noexcept;
  v_i64_4 &operator>>=(v_i64_4 &a, const v_i64_4 &b) noexcept;
  v_i64_4 &operator>>=(v_i64_4 &a, const v_ui64_4 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_i64_4 &v);
}
