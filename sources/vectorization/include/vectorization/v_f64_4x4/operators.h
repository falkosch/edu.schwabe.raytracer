#pragma once

#include "type.h"

namespace vectorization {
  v_f64_4x4 operator-(const v_f64_4x4 &v) noexcept;

  v_f64_4x4 operator+(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator-(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator*(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator/(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator%(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator&(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator|(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator^(const v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator+=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator-=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator*=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator/=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator%=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator&=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator|=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;

  v_f64_4x4 operator^=(v_f64_4x4 &a, const v_f64_4x4 &b) noexcept;
}
