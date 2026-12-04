#pragma once

#include "type.h"

#include <ostream>

namespace vectorization {
  v_ui64_8 operator~(const v_ui64_8 &v) noexcept;

  v_ui64_8::VectorBoolType operator!(const v_ui64_8 &v) noexcept;

  v_ui64_8 operator+(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator-(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  // Wraps around on overflow
  v_ui64_8 operator*(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator&(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator|(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator^(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator<<(const v_ui64_8 &a, Int_64 count) noexcept;

  v_ui64_8 operator<<(const v_ui64_8 &a, UInt_64 count) noexcept;

  v_ui64_8 operator<<(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 operator>>(const v_ui64_8 &a, Int_64 count) noexcept;

  v_ui64_8 operator>>(const v_ui64_8 &a, UInt_64 count) noexcept;

  v_ui64_8 operator>>(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8::VectorBoolType operator<(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8::VectorBoolType operator>(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8::VectorBoolType operator==(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8::VectorBoolType operator!=(const v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  v_ui64_8 &operator+=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator-=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator*=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator&=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator|=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator^=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator<<=(v_ui64_8 &a, Int_64 count) noexcept;
  v_ui64_8 &operator<<=(v_ui64_8 &a, UInt_64 count) noexcept;
  v_ui64_8 &operator<<=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;
  v_ui64_8 &operator>>=(v_ui64_8 &a, Int_64 count) noexcept;
  v_ui64_8 &operator>>=(v_ui64_8 &a, UInt_64 count) noexcept;
  v_ui64_8 &operator>>=(v_ui64_8 &a, const v_ui64_8 &b) noexcept;

  std::ostream &operator<<(std::ostream &stream, const v_ui64_8 &v);
}
