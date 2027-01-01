#pragma once

#include "type.h"

namespace vectorization {
  v_f32_8 log(const v_f32_8 &v) noexcept;

  v_f32_8 exp(const v_f32_8 &v) noexcept;

  v_f32_8 pow(const v_f32_8 &v, const v_f32_8 &exponent) noexcept;
  v_f32_8 pow(const v_f32_8 &v, v_f32_8::ValueType exponent) noexcept;

  // The cube root of either sign, within 2e-7 of the exact one for 0 and from 1e-24 to 1e28
  v_f32_8 cbrt(const v_f32_8 &v) noexcept;

  // The angle of the point (x, y) in (-pi, pi], lane-wise: 0 along +x, pi / 2 along +y. x comes first, as in the
  // library's scalar atan2, unlike std::atan2(y, x)! The point (0, 0) gives 0, and a negative zero counts as zero.
  // Within 2e-7 of the exact angle.
  v_f32_8 atan2(const v_f32_8 &x, const v_f32_8 &y) noexcept;

  // sin, cos and sincos hold for angles of a magnitude below 2^31 pi / 4 (1.69e9): beyond it the conversion of
  // the angle's octant to 32 bits overflows, and the result is no sine or cosine (infinity, NaN). The 64-bit vectors
  // take any finite angle.
  v_f32_8 sin(const v_f32_8 &v) noexcept;

  v_f32_8 cos(const v_f32_8 &v) noexcept;

  void sincos(const v_f32_8 &v, v_f32_8 &outSin, v_f32_8 &outCos) noexcept;
}
