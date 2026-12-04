#pragma once

#include "type.h"

namespace vectorization {
  // All results have 8 bits and wrap around on overflow like the operators, also the sums over the components.

  v_i8_32 andnot(const v_i8_32 &a, const v_i8_32 &b) noexcept;

  // Returns a bitmask indicating components with negative values, one bit per component (VectorBits::X1 ... X32).
  [[nodiscard]] Int_32 isNegative(const v_i8_32 &v) noexcept;

  v_i8_32 abs(const v_i8_32 &v) noexcept;

  v_i8_32 sqr(const v_i8_32 &v) noexcept;

  v_i8_32 min(const v_i8_32 &a, const v_i8_32 &b) noexcept;
  v_i8_32 minv(const v_i8_32 &v) noexcept;
  [[nodiscard]] v_i8_32::ValueType min(const v_i8_32 &v) noexcept;

  v_i8_32 max(const v_i8_32 &a, const v_i8_32 &b) noexcept;
  v_i8_32 maxv(const v_i8_32 &v) noexcept;
  [[nodiscard]] v_i8_32::ValueType max(const v_i8_32 &v) noexcept;

  v_i8_32 horizontalSumv(const v_i8_32 &v) noexcept;
  [[nodiscard]] v_i8_32::ValueType horizontalSum(const v_i8_32 &v) noexcept;

  v_i8_32 dotv(const v_i8_32 &a, const v_i8_32 &b) noexcept;
  [[nodiscard]] v_i8_32::ValueType dot(const v_i8_32 &a, const v_i8_32 &b) noexcept;

  // Integer lengths and distances are Manhattan lengths: the sum of the absolute component values.
  v_i8_32 lengthv(const v_i8_32 &v) noexcept;
  [[nodiscard]] v_i8_32::ValueType length(const v_i8_32 &v) noexcept;

  v_i8_32 distancev(const v_i8_32 &a, const v_i8_32 &b) noexcept;
  [[nodiscard]] v_i8_32::ValueType distance(const v_i8_32 &a, const v_i8_32 &b) noexcept;

  // a * b + c
  v_i8_32 multiplyAdd(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;
  // a * b - c
  v_i8_32 multiplySub(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;
  // a * b with alternating sub/add of c: even-indexed components subtract, odd-indexed add
  v_i8_32 multiplyAddSub(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;
  // a * b with alternating add/sub of c: even-indexed components add, odd-indexed subtract
  v_i8_32 multiplySubAdd(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;
  // -(a * b) + c
  v_i8_32 negativeMultiplyAdd(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;
  // -(a * b) - c
  v_i8_32 negativeMultiplySub(const v_i8_32 &a, const v_i8_32 &b, const v_i8_32 &c) noexcept;

  // Alternately subtracts and adds: even-indexed components are subtracted, odd-indexed are added.
  v_i8_32 addSubtract(const v_i8_32 &a, const v_i8_32 &b) noexcept;

  // Remainder of the truncating division per component, like operator%: the result has the sign of a.
  v_i8_32 modulo(const v_i8_32 &a, const v_i8_32 &b) noexcept;

  v_i8_32 clamp(const v_i8_32 &v, const v_i8_32 &lower, const v_i8_32 &upper) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index.
  [[nodiscard]] ASizeT argmin(const v_i8_32 &v) noexcept;
  [[nodiscard]] ASizeT argmax(const v_i8_32 &v) noexcept;

  // The tests are bitwise: allTrue needs all bits of the tested components set, anyTrue any bit, allFalse none and
  // anyFalse not all. Comparison masks set all or none of a component's bits.
  [[nodiscard]] bool anyTrue(const v_i8_32 &v) noexcept;
  [[nodiscard]] bool anyFalse(const v_i8_32 &v) noexcept;
  [[nodiscard]] bool allTrue(const v_i8_32 &v) noexcept;
  [[nodiscard]] bool allFalse(const v_i8_32 &v) noexcept;
}
