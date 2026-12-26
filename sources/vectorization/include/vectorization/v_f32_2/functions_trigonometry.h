#pragma once

#include "type.h"

namespace vectorization {
  v_f32_2 log(const v_f32_2 &v) noexcept;

  v_f32_2 exp(const v_f32_2 &v) noexcept;

  v_f32_2 pow(const v_f32_2 &v, const v_f32_2 &exponent) noexcept;
  v_f32_2 pow(const v_f32_2 &v, v_f32_2::ValueType exponent) noexcept;

  // The angle of the point (x, y) in (-pi, pi], component-wise, as v_f32_4's: x comes first, unlike
  // std::atan2(y, x)!
  v_f32_2 atan2(const v_f32_2 &x, const v_f32_2 &y) noexcept;

  v_f32_2 sin(const v_f32_2 &v) noexcept;

  v_f32_2 cos(const v_f32_2 &v) noexcept;

  void sincos(const v_f32_2 &v, v_f32_2 &outSin, v_f32_2 &outCos) noexcept;
}
