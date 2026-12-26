#pragma once

#include "type.h"

namespace vectorization {
  v_f64_3 log(const v_f64_3 &v) noexcept;

  v_f64_3 exp(const v_f64_3 &v) noexcept;

  v_f64_3 pow(const v_f64_3 &v, const v_f64_3 &exponent) noexcept;
  v_f64_3 pow(const v_f64_3 &v, v_f64_3::ValueType exponent) noexcept;

  // The angle of the point (x, y) in (-pi, pi], component-wise, as v_f64_4's: x comes first, unlike
  // std::atan2(y, x)!
  v_f64_3 atan2(const v_f64_3 &x, const v_f64_3 &y) noexcept;

  v_f64_3 sin(const v_f64_3 &v) noexcept;

  v_f64_3 cos(const v_f64_3 &v) noexcept;

  void sincos(const v_f64_3 &v, v_f64_3 &outSin, v_f64_3 &outCos) noexcept;
}
