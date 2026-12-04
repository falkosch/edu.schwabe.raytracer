#include "vectorization/v_f32_2/functions_trigonometry.h"

#include "vectorization/v_f32_2/accessors.h"

#include "vectorization/v_f32_4/functions_trigonometry.h"
#include "vectorization/v_f32_4/type.h"

// The lane-wise functions are the ones of v_f32_4: whatever the upper lanes hold stays in the upper lanes.
namespace vectorization {
  v_f32_2 log(const v_f32_2 &v) noexcept {
    return log(v_f32_4(v.components)).components;
  }

  v_f32_2 exp(const v_f32_2 &v) noexcept {
    return exp(v_f32_4(v.components)).components;
  }

  v_f32_2 pow(const v_f32_2 &v, const v_f32_2 &exponent) noexcept {
    return pow(v_f32_4(v.components), v_f32_4(exponent.components)).components;
  }

  v_f32_2 pow(const v_f32_2 &v, const v_f32_2::ValueType exponent) noexcept {
    return pow(v_f32_4(v.components), exponent).components;
  }

  v_f32_2 atan2(const v_f32_2 &x, const v_f32_2 &y) noexcept {
    return atan2(v_f32_4(x.components), v_f32_4(y.components)).components;
  }

  v_f32_2 sin(const v_f32_2 &v) noexcept {
    return sin(v_f32_4(v.components)).components;
  }

  v_f32_2 cos(const v_f32_2 &v) noexcept {
    return cos(v_f32_4(v.components)).components;
  }

  void sincos(const v_f32_2 &v, v_f32_2 &outSin, v_f32_2 &outCos) noexcept {
    v_f32_4 s;
    v_f32_4 c;
    sincos(v_f32_4(v.components), s, c);
    outSin = s.components;
    outCos = c.components;
  }
}
