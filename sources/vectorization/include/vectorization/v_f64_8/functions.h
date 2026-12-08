#pragma once

#include "type.h"

namespace vectorization {
  // One bit per lane (VectorBits::X1 ... X8), set where the lane is negative: where its sign bit is set
  [[nodiscard]] v_f64_8::BoolType isNegative(const v_f64_8 &v) noexcept;

  v_f64_8::VectorBoolType isNaN(const v_f64_8 &v) noexcept;
  v_f64_8::VectorBoolType isNaN(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 abs(const v_f64_8 &v) noexcept;
  v_f64_8 sqr(const v_f64_8 &v) noexcept;

  v_f64_8 sqrt(const v_f64_8 &v) noexcept;
  v_f64_8 reciprocal(const v_f64_8 &v) noexcept;
  v_f64_8 rsqrt(const v_f64_8 &v) noexcept;

  v_f64_8 ceil(const v_f64_8 &v) noexcept;
  v_f64_8 floor(const v_f64_8 &v) noexcept;
  v_f64_8 round(const v_f64_8 &v) noexcept;
  v_f64_8 fract(const v_f64_8 &v) noexcept;

  v_f64_8 min(const v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 minv(const v_f64_8 &v) noexcept;
  [[nodiscard]] v_f64_8::ValueType min(const v_f64_8 &v) noexcept;

  v_f64_8 max(const v_f64_8 &a, const v_f64_8 &b) noexcept;
  v_f64_8 maxv(const v_f64_8 &v) noexcept;
  [[nodiscard]] v_f64_8::ValueType max(const v_f64_8 &v) noexcept;

  v_f64_8 horizontalSumv(const v_f64_8 &v) noexcept;
  [[nodiscard]] v_f64_8::ValueType horizontalSum(const v_f64_8 &v) noexcept;

  v_f64_8 dotv(const v_f64_8 &a, const v_f64_8 &b) noexcept;
  [[nodiscard]] v_f64_8::ValueType dot(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 lengthv(const v_f64_8 &v) noexcept;
  [[nodiscard]] v_f64_8::ValueType length(const v_f64_8 &v) noexcept;
  v_f64_8 rlengthv(const v_f64_8 &v) noexcept;
  [[nodiscard]] v_f64_8::ValueType rlength(const v_f64_8 &v) noexcept;

  v_f64_8 normalize(const v_f64_8 &v) noexcept;

  v_f64_8 distancev(const v_f64_8 &a, const v_f64_8 &b) noexcept;
  [[nodiscard]] v_f64_8::ValueType distance(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 reflect(const v_f64_8 &incident, const v_f64_8 &normal) noexcept;
  v_f64_8 reflect(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI) noexcept;

  // refractEta takes the ratio of refraction indices in all components of eta. refract takes the ratio for
  // entering (NdotI < 0) in the first and the one for leaving in the second component, like v_f32_8.
  v_f64_8 refractEta(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &eta) noexcept;
  v_f64_8 refractEta(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI, const v_f64_8 &eta) noexcept;
  v_f64_8 refract(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &eta) noexcept;
  v_f64_8 refract(const v_f64_8 &incident, const v_f64_8 &normal, const v_f64_8 &NdotI, const v_f64_8 &eta) noexcept;
  v_f64_8 refract(
      const v_f64_8::VectorBoolType &cullingOrientation, const v_f64_8 &incident, const v_f64_8 &normal,
      const v_f64_8 &eta
  ) noexcept;
  v_f64_8 refract(
      const v_f64_8::VectorBoolType &cullingOrientation, const v_f64_8 &incident, const v_f64_8 &normal,
      const v_f64_8 &NdotI, const v_f64_8 &eta
  ) noexcept;

  v_f64_8 mix(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &factor) noexcept;
  v_f64_8 mix(const v_f64_8 &a, const v_f64_8 &b, v_f64_8::ValueType factor) noexcept;

  v_f64_8 multiplyAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;
  v_f64_8 multiplySub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;
  v_f64_8 multiplyAddSub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;
  v_f64_8 multiplySubAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;
  v_f64_8 negativeMultiplyAdd(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;
  v_f64_8 negativeMultiplySub(const v_f64_8 &a, const v_f64_8 &b, const v_f64_8 &c) noexcept;

  // Alternately subtracts and adds: even-indexed components are subtracted, odd-indexed are added.
  v_f64_8 addSubtract(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  // Floors like v_f64_4: the result has the sign of b.
  v_f64_8 modulo(const v_f64_8 &a, const v_f64_8 &b) noexcept;

  v_f64_8 clamp(const v_f64_8 &v, const v_f64_8 &lower, const v_f64_8 &upper) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index. With NaN components the
  // index is unspecified, but a valid one.
  [[nodiscard]] ASizeT argmin(const v_f64_8 &v) noexcept;
  [[nodiscard]] ASizeT argmax(const v_f64_8 &v) noexcept;

  // A component is true if its sign bit is set, like isNegative tests it and comparison masks set it.
  [[nodiscard]] bool anyTrue(const v_f64_8 &v) noexcept;
  [[nodiscard]] bool anyFalse(const v_f64_8 &v) noexcept;
  [[nodiscard]] bool allTrue(const v_f64_8 &v) noexcept;
  [[nodiscard]] bool allFalse(const v_f64_8 &v) noexcept;

  // values[indices[i]] in lane i: a table read by an index per lane (each an element of the array)
  v_f64_8 gather(const v_f64_8::ValueType *values, const v_i64_8 &indices) noexcept;
}
