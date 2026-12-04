#include "vectorization/v_f64_8/functions_trigonometry.h"

#include "vectorization/v_f64_8/accessors.h"

#include "vectorization/v_f64_4/functions_trigonometry.h"

namespace vectorization {
  v_f64_8 log(const v_f64_8 &v) noexcept {
    return v_f64_8(log(lowerHalf(v)), log(upperHalf(v)));
  }

  v_f64_8 exp(const v_f64_8 &v) noexcept {
    return v_f64_8(exp(lowerHalf(v)), exp(upperHalf(v)));
  }

  v_f64_8 pow(const v_f64_8 &v, const v_f64_8 &exponent) noexcept {
    return v_f64_8(pow(lowerHalf(v), lowerHalf(exponent)), pow(upperHalf(v), upperHalf(exponent)));
  }

  v_f64_8 pow(const v_f64_8 &v, const v_f64_8::ValueType exponent) noexcept {
    return v_f64_8(pow(lowerHalf(v), exponent), pow(upperHalf(v), exponent));
  }

  v_f64_8 cbrt(const v_f64_8 &v) noexcept {
    return v_f64_8(cbrt(lowerHalf(v)), cbrt(upperHalf(v)));
  }

  v_f64_8 atan2(const v_f64_8 &x, const v_f64_8 &y) noexcept {
    return v_f64_8(atan2(lowerHalf(x), lowerHalf(y)), atan2(upperHalf(x), upperHalf(y)));
  }

  v_f64_8 sin(const v_f64_8 &v) noexcept {
    return v_f64_8(sin(lowerHalf(v)), sin(upperHalf(v)));
  }

  v_f64_8 cos(const v_f64_8 &v) noexcept {
    return v_f64_8(cos(lowerHalf(v)), cos(upperHalf(v)));
  }

  void sincos(const v_f64_8 &v, v_f64_8 &outSin, v_f64_8 &outCos) noexcept {
    v_f64_8::HalfVectorType lowerSin, upperSin, lowerCos, upperCos;
    sincos(lowerHalf(v), lowerSin, lowerCos);
    sincos(upperHalf(v), upperSin, upperCos);
    outSin = v_f64_8(lowerSin, upperSin);
    outCos = v_f64_8(lowerCos, upperCos);
  }
}
