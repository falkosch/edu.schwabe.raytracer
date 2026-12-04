#pragma once

#include "type.h"

// Every function handles exactly the two components x and y: the horizontal ones (min, horizontalSum, dot, length,
// argmin, anyTrue, ...) take x and y only, and the "v" variants broadcast their result to both components.
namespace vectorization {
  v_i32_2 min(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  v_i32_2 minv(const v_i32_2 &v) noexcept;

  [[nodiscard]] v_i32_2::ValueType min(const v_i32_2 &v) noexcept;

  v_i32_2 max(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  v_i32_2 maxv(const v_i32_2 &v) noexcept;

  [[nodiscard]] v_i32_2::ValueType max(const v_i32_2 &v) noexcept;

  v_i32_2 horizontalSumv(const v_i32_2 &v) noexcept;

  [[nodiscard]] v_i32_2::ValueType horizontalSum(const v_i32_2 &v) noexcept;

  v_i32_2 dotv(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  [[nodiscard]] v_i32_2::ValueType dot(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  // Integer lengths and distances are Manhattan lengths: the sum of the absolute component values
  v_i32_2 lengthv(const v_i32_2 &v) noexcept;

  [[nodiscard]] v_i32_2::ValueType length(const v_i32_2 &v) noexcept;

  v_i32_2 distancev(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  [[nodiscard]] v_i32_2::ValueType distance(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  // a * b + c; the family wraps around on overflow like the operators
  v_i32_2 multiplyAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // a * b - c
  v_i32_2 multiplySub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // a * b, c subtracted in x, added in y
  v_i32_2 multiplyAddSub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // a * b, c added in x, subtracted in y
  v_i32_2 multiplySubAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // -(a * b) + c
  v_i32_2 negativeMultiplyAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // -(a * b) - c
  v_i32_2 negativeMultiplySub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept;

  // Alternately subtracts and adds: {a.x - b.x, a.y + b.y}
  v_i32_2 addSubtract(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  v_i32_2 sqr(const v_i32_2 &v) noexcept;

  // Remainder of the truncating division per component, like operator%: the result has the sign of a
  v_i32_2 modulo(const v_i32_2 &a, const v_i32_2 &b) noexcept;

  v_i32_2 clamp(const v_i32_2 &v, const v_i32_2 &lower, const v_i32_2 &upper) noexcept;

  // Index of the smallest/largest component; of two equal ones, the higher index (Y)
  [[nodiscard]] ASizeT argmin(const v_i32_2 &v) noexcept;

  [[nodiscard]] ASizeT argmax(const v_i32_2 &v) noexcept;

  // The tests are bitwise over x and y: allTrue needs all their bits set, anyTrue any bit, allFalse none and
  // anyFalse not all. Comparison masks set all or none of a component's bits.
  [[nodiscard]] bool anyTrue(const v_i32_2 &v) noexcept;

  [[nodiscard]] bool anyFalse(const v_i32_2 &v) noexcept;

  [[nodiscard]] bool allTrue(const v_i32_2 &v) noexcept;

  [[nodiscard]] bool allFalse(const v_i32_2 &v) noexcept;

  // A bitmask of VectorBits with a set bit for each negative component, of x and y
  [[nodiscard]] v_i32_2::BoolType isNegative(const v_i32_2 &v) noexcept;

  v_i32_2 abs(const v_i32_2 &v) noexcept;

  // returns ((~a) & b)
  v_i32_2 andnot(const v_i32_2 &a, const v_i32_2 &b) noexcept;
}
