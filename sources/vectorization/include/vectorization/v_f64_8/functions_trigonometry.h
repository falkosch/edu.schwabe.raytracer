#pragma once

#include "type.h"

namespace vectorization {
  v_f64_8 log(const v_f64_8 &v) noexcept;

  v_f64_8 exp(const v_f64_8 &v) noexcept;

  v_f64_8 pow(const v_f64_8 &v, const v_f64_8 &exponent) noexcept;
  v_f64_8 pow(const v_f64_8 &v, v_f64_8::ValueType exponent) noexcept;

  // The cube root of either sign and the angle of the point (x, y) in (-pi, pi], lane-wise, as v_f64_4's:
  // atan2 takes x first, unlike std::atan2(y, x)!
  v_f64_8 cbrt(const v_f64_8 &v) noexcept;
  v_f64_8 atan2(const v_f64_8 &x, const v_f64_8 &y) noexcept;

  v_f64_8 sin(const v_f64_8 &v) noexcept;

  v_f64_8 cos(const v_f64_8 &v) noexcept;

  void sincos(const v_f64_8 &v, v_f64_8 &outSin, v_f64_8 &outCos) noexcept;
}
