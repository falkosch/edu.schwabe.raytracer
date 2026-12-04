#pragma once

#include "type.h"

// Every function handles exactly the three components x, y and z: the horizontal ones (min, horizontalSum, dot,
// length, argmin, anyTrue, ...) are what the "3" variants are on v_f32_4, and the "v" variants broadcast their result
// to the three components.
namespace vectorization {
  v_f32_3 min(const v_f32_3 &a, const v_f32_3 &b) noexcept;
  v_f32_3 minv(const v_f32_3 &v) noexcept;
  [[nodiscard]] v_f32_3::ValueType min(const v_f32_3 &v) noexcept;

  v_f32_3 max(const v_f32_3 &a, const v_f32_3 &b) noexcept;
  v_f32_3 maxv(const v_f32_3 &v) noexcept;
  [[nodiscard]] v_f32_3::ValueType max(const v_f32_3 &v) noexcept;

  v_f32_3 horizontalSumv(const v_f32_3 &v) noexcept;
  [[nodiscard]] v_f32_3::ValueType horizontalSum(const v_f32_3 &v) noexcept;

  v_f32_3 dotv(const v_f32_3 &a, const v_f32_3 &b) noexcept;
  [[nodiscard]] v_f32_3::ValueType dot(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 lengthv(const v_f32_3 &v) noexcept;
  [[nodiscard]] v_f32_3::ValueType length(const v_f32_3 &v) noexcept;
  v_f32_3 rlengthv(const v_f32_3 &v) noexcept;
  [[nodiscard]] v_f32_3::ValueType rlength(const v_f32_3 &v) noexcept;

  v_f32_3 normalize(const v_f32_3 &v) noexcept;

  v_f32_3 distancev(const v_f32_3 &a, const v_f32_3 &b) noexcept;
  [[nodiscard]] v_f32_3::ValueType distance(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 reflect(const v_f32_3 &incident, const v_f32_3 &normal) noexcept;
  v_f32_3 reflect(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI) noexcept;

  v_f32_3 refractEta(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &eta) noexcept;
  v_f32_3
  refractEta(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI, const v_f32_3 &eta) noexcept;
  v_f32_3 refract(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &eta) noexcept;
  v_f32_3 refract(const v_f32_3 &incident, const v_f32_3 &normal, const v_f32_3 &NdotI, const v_f32_3 &eta) noexcept;
  v_f32_3 refract(
      const v_f32_3::VectorBoolType &cullingOrientation, const v_f32_3 &incident, const v_f32_3 &normal,
      const v_f32_3 &eta
  ) noexcept;
  v_f32_3 refract(
      const v_f32_3::VectorBoolType &cullingOrientation, const v_f32_3 &incident, const v_f32_3 &normal,
      const v_f32_3 &NdotI, const v_f32_3 &eta
  ) noexcept;

  v_f32_3 mix(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &factor) noexcept;
  v_f32_3 mix(const v_f32_3 &a, const v_f32_3 &b, v_f32_3::ValueType factor) noexcept;

  v_f32_3 multiplyAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;
  v_f32_3 multiplySub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;
  v_f32_3 multiplyAddSub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;
  v_f32_3 multiplySubAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;
  v_f32_3 negativeMultiplyAdd(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;
  v_f32_3 negativeMultiplySub(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &c) noexcept;

  // Returns a bitmask of VectorBits indicating components with negative values (X, Y and Z only). A set bit
  // indicates a value less than "0.0".
  [[nodiscard]] v_f32_3::BoolType isNegative(const v_f32_3 &v) noexcept;
  v_f32_3::VectorBoolType isNaN(const v_f32_3 &v) noexcept;
  // Checks whether a or b has NaN values
  v_f32_3::VectorBoolType isNaN(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  // Alternately subtracts and adds: even-indexed components are subtracted, odd-indexed are added.
  // x(out) = x(a) - x(b);
  // y(out) = y(a) + y(b);
  // z(out) = z(a) - z(b);
  v_f32_3 addSubtract(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 sqr(const v_f32_3 &v) noexcept;
  v_f32_3 sqrt(const v_f32_3 &v) noexcept;
  v_f32_3 reciprocal(const v_f32_3 &v) noexcept;
  v_f32_3 rsqrt(const v_f32_3 &v) noexcept;

  v_f32_3 ceil(const v_f32_3 &v) noexcept;
  v_f32_3 floor(const v_f32_3 &v) noexcept;
  v_f32_3 round(const v_f32_3 &v) noexcept;
  v_f32_3 fract(const v_f32_3 &v) noexcept;

  v_f32_3 modulo(const v_f32_3 &a, const v_f32_3 &b) noexcept;
  v_f32_3 abs(const v_f32_3 &v) noexcept;
  v_f32_3 clamp(const v_f32_3 &v, const v_f32_3 &lower, const v_f32_3 &upper) noexcept;

  v_f32_3 cross(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index. With NaN components the
  // index is unspecified, but a valid one.
  [[nodiscard]] ASizeT argmin(const v_f32_3 &v) noexcept;
  [[nodiscard]] ASizeT argmax(const v_f32_3 &v) noexcept;

  // A component is true if its sign bit is set, like isNegative tests it and comparison masks set it.
  [[nodiscard]] bool anyTrue(const v_f32_3 &v) noexcept;
  [[nodiscard]] bool anyFalse(const v_f32_3 &v) noexcept;
  [[nodiscard]] bool allTrue(const v_f32_3 &v) noexcept;
  [[nodiscard]] bool allFalse(const v_f32_3 &v) noexcept;
}
