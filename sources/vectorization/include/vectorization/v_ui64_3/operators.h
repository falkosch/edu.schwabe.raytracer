#pragma once

#include "type.h"

#include "vectorization/v_i64_3/type.h"

#include <ostream>

// x / 0 and x % 0 behave like the scalar operators (the fourth lane is never divided); the others wrap around.
namespace vectorization {
  v_ui64_3 operator!(const v_ui64_3 &v) noexcept;

  v_ui64_3 operator~(const v_ui64_3 &v) noexcept;

  v_ui64_3 operator+(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator-(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator*(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator/(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator%(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator&(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator|(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator^(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const Int_32 count) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const UInt_32 count) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const Int_64 count) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const UInt_64 count) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator<<(const v_ui64_3 &a, const v_i64_3 &b) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const Int_32 count) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const UInt_32 count) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const Int_64 count) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const UInt_64 count) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator>>(const v_ui64_3 &a, const v_i64_3 &b) noexcept;

  v_ui64_3 operator<(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator>(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator<=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator>=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator==(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 operator!=(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator+=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator-=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator*=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator/=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator%=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator&=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator|=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator^=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const Int_32 count) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const UInt_32 count) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const Int_64 count) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const UInt_64 count) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator<<=(v_ui64_3 &a, const v_i64_3 &b) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const Int_32 count) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const UInt_32 count) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const Int_64 count) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const UInt_64 count) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 &operator>>=(v_ui64_3 &a, const v_i64_3 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_ui64_3 &v);
}
