#pragma once

#include "type.h"

// Every function handles exactly the three components x, y and z: the horizontal ones (min, horizontalSum, dot,
// length, argmin, anyTrue, ...) are what the "3" variants are on v_i32_4, and the "v" variants broadcast their result
// to the three components.
namespace vectorization {
  v_i32_3 min(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  v_i32_3 minv(const v_i32_3 &v) noexcept;

  [[nodiscard]] v_i32_3::ValueType min(const v_i32_3 &v) noexcept;

  v_i32_3 max(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  v_i32_3 maxv(const v_i32_3 &v) noexcept;

  [[nodiscard]] v_i32_3::ValueType max(const v_i32_3 &v) noexcept;

  v_i32_3 horizontalSumv(const v_i32_3 &v) noexcept;

  [[nodiscard]] v_i32_3::ValueType horizontalSum(const v_i32_3 &v) noexcept;

  v_i32_3 dotv(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  [[nodiscard]] v_i32_3::ValueType dot(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  // Integer lengths and distances are Manhattan lengths: the sum of the absolute component values
  v_i32_3 lengthv(const v_i32_3 &v) noexcept;

  [[nodiscard]] v_i32_3::ValueType length(const v_i32_3 &v) noexcept;

  v_i32_3 distancev(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  [[nodiscard]] v_i32_3::ValueType distance(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  // a * b + c; the family wraps around on overflow like the operators
  v_i32_3 multiplyAdd(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // a * b - c
  v_i32_3 multiplySub(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // a * b, c subtracted in x and z, added in y
  v_i32_3 multiplyAddSub(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // a * b, c added in x and z, subtracted in y
  v_i32_3 multiplySubAdd(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // -(a * b) + c
  v_i32_3 negativeMultiplyAdd(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // -(a * b) - c
  v_i32_3 negativeMultiplySub(const v_i32_3 &a, const v_i32_3 &b, const v_i32_3 &c) noexcept;

  // Alternately subtracts and adds: {a.x - b.x, a.y + b.y, a.z - b.z}
  v_i32_3 addSubtract(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  v_i32_3 sqr(const v_i32_3 &v) noexcept;

  // Remainder of the truncating division per component, like operator%: the result has the sign of a
  v_i32_3 modulo(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  v_i32_3 clamp(const v_i32_3 &v, const v_i32_3 &lower, const v_i32_3 &upper) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index
  [[nodiscard]] ASizeT argmin(const v_i32_3 &v) noexcept;

  [[nodiscard]] ASizeT argmax(const v_i32_3 &v) noexcept;

  // The tests are bitwise over x, y and z: allTrue needs all their bits set, anyTrue any bit, allFalse none and
  // anyFalse not all. Comparison masks set all or none of a component's bits.
  [[nodiscard]] bool anyTrue(const v_i32_3 &v) noexcept;

  [[nodiscard]] bool anyFalse(const v_i32_3 &v) noexcept;

  [[nodiscard]] bool allTrue(const v_i32_3 &v) noexcept;

  [[nodiscard]] bool allFalse(const v_i32_3 &v) noexcept;

  // A bitmask of VectorBits with a set bit for each negative component, of x, y and z
  [[nodiscard]] v_i32_3::BoolType isNegative(const v_i32_3 &v) noexcept;

  v_i32_3 abs(const v_i32_3 &v) noexcept;

  // returns ((~a) & b)
  v_i32_3 andnot(const v_i32_3 &a, const v_i32_3 &b) noexcept;
}
