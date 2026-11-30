#include "vectorization/v_f32_3/functions_trigonometry.h"

#include "vectorization/v_f32_3/accessors.h"

#include "vectorization/v_f32_4/functions_trigonometry.h"
#include "vectorization/v_f32_4/type.h"

#include "vectorization/functions/pow.h"

// The lane-wise functions are the ones of v_f32_4: whatever the fourth lane holds stays in the fourth lane.
namespace vectorization {
  v_f32_3 log(const v_f32_3 &v) noexcept {
    return log(v_f32_4(v.components)).components;
  }

  v_f32_3 exp(const v_f32_3 &v) noexcept {
    return exp(v_f32_4(v.components)).components;
  }

  v_f32_3 pow(const v_f32_3 &v, const v_f32_3 &exponent) noexcept {
    return v_f32_3(pow(x(v), x(exponent)), pow(y(v), y(exponent)), pow(z(v), z(exponent)));
  }

  v_f32_3 pow(const v_f32_3 &v, const v_f32_3::ValueType exponent) noexcept {
    return v_f32_3(pow(x(v), exponent), pow(y(v), exponent), pow(z(v), exponent));
  }

  v_f32_3 sin(const v_f32_3 &v) noexcept {
    return sin(v_f32_4(v.components)).components;
  }

  v_f32_3 cos(const v_f32_3 &v) noexcept {
    return cos(v_f32_4(v.components)).components;
  }

  void sincos(const v_f32_3 &v, v_f32_3 &outSin, v_f32_3 &outCos) noexcept {
    v_f32_4 s;
    v_f32_4 c;
    sincos(v_f32_4(v.components), s, c);
    outSin = s.components;
    outCos = c.components;
  }
}
