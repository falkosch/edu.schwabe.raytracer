#pragma once

#include "type.h"

namespace vectorization {
  v_f32_3 log(const v_f32_3 &v) noexcept;

  v_f32_3 exp(const v_f32_3 &v) noexcept;

  v_f32_3 pow(const v_f32_3 &v, const v_f32_3 &exponent) noexcept;
  v_f32_3 pow(const v_f32_3 &v, v_f32_3::ValueType exponent) noexcept;

  v_f32_3 sin(const v_f32_3 &v) noexcept;

  v_f32_3 cos(const v_f32_3 &v) noexcept;

  void sincos(const v_f32_3 &v, v_f32_3 &outSin, v_f32_3 &outCos) noexcept;
}
