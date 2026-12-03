#pragma once

#include "type.h"

namespace vectorization {
  v_f32_4 log(const v_f32_4 &v) noexcept;
  v_f32_4 log3(const v_f32_4 &v) noexcept;

  v_f32_4 exp(const v_f32_4 &v) noexcept;
  v_f32_4 exp3(const v_f32_4 &v) noexcept;

  v_f32_4 pow(const v_f32_4 &v, const v_f32_4 &exponent) noexcept;
  v_f32_4 pow(const v_f32_4 &v, v_f32_4::ValueType exponent) noexcept;
  v_f32_4 pow3(const v_f32_4 &v, const v_f32_4 &exponent) noexcept;
  v_f32_4 pow3(const v_f32_4 &v, v_f32_4::ValueType exponent) noexcept;

  // The cube root, lane-wise, of negative values too. Within 2e-7 of the exact one, relative to it, for 0 and for
  // magnitudes from 1e-24 to 1e28 (beyond them, clang's order of the products under fp:fast underflows or overflows).
  v_f32_4 cbrt(const v_f32_4 &v) noexcept;

  // v_f32_4he angle of the point (x, y) in (-pi, pi], lane-wise, with the arguments in the scalar atan2's order: 0 along +x,
  // pi / 2 along +y. v_f32_4he point (0, 0) gives 0, and a negative zero counts as zero. Within 2e-7 of the exact angle.
  v_f32_4 atan2(const v_f32_4 &x, const v_f32_4 &y) noexcept;

  v_f32_4 sin(const v_f32_4 &v) noexcept;
  v_f32_4 sin3(const v_f32_4 &v) noexcept;

  v_f32_4 cos(const v_f32_4 &v) noexcept;
  v_f32_4 cos3(const v_f32_4 &v) noexcept;

  void sincos(const v_f32_4 &v, v_f32_4 &outSin, v_f32_4 &outCos) noexcept;
}
