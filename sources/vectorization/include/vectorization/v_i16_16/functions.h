#pragma once

#include "type.h"

namespace vectorization {
  // All results have 16 bits and wrap around on overflow like the operators, also the sums over the components.

  v_i16_16 andnot(const v_i16_16 &a, const v_i16_16 &b) noexcept;

  // Returns a bitmask indicating components with negative values, one bit per component (VectorBits::X1 ... X16).
  [[nodiscard]] Int_32 isNegative(const v_i16_16 &v) noexcept;

  v_i16_16 abs(const v_i16_16 &v) noexcept;

  v_i16_16 sqr(const v_i16_16 &v) noexcept;

  v_i16_16 min(const v_i16_16 &a, const v_i16_16 &b) noexcept;
  v_i16_16 minv(const v_i16_16 &v) noexcept;
  [[nodiscard]] v_i16_16::ValueType min(const v_i16_16 &v) noexcept;

  v_i16_16 max(const v_i16_16 &a, const v_i16_16 &b) noexcept;
  v_i16_16 maxv(const v_i16_16 &v) noexcept;
  [[nodiscard]] v_i16_16::ValueType max(const v_i16_16 &v) noexcept;

  v_i16_16 horizontalSumv(const v_i16_16 &v) noexcept;
  [[nodiscard]] v_i16_16::ValueType horizontalSum(const v_i16_16 &v) noexcept;

  v_i16_16 dotv(const v_i16_16 &a, const v_i16_16 &b) noexcept;
  [[nodiscard]] v_i16_16::ValueType dot(const v_i16_16 &a, const v_i16_16 &b) noexcept;

  // Integer lengths and distances are Manhattan lengths: the sum of the absolute component values.
  v_i16_16 lengthv(const v_i16_16 &v) noexcept;
  [[nodiscard]] v_i16_16::ValueType length(const v_i16_16 &v) noexcept;

  v_i16_16 distancev(const v_i16_16 &a, const v_i16_16 &b) noexcept;
  [[nodiscard]] v_i16_16::ValueType distance(const v_i16_16 &a, const v_i16_16 &b) noexcept;

  // a * b + c
  v_i16_16 multiplyAdd(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;
  // a * b - c
  v_i16_16 multiplySub(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;
  // a * b with alternating sub/add of c: even-indexed components subtract, odd-indexed add
  v_i16_16 multiplyAddSub(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;
  // a * b with alternating add/sub of c: even-indexed components add, odd-indexed subtract
  v_i16_16 multiplySubAdd(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;
  // -(a * b) + c
  v_i16_16 negativeMultiplyAdd(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;
  // -(a * b) - c
  v_i16_16 negativeMultiplySub(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &c) noexcept;

  // Alternately subtracts and adds: even-indexed components are subtracted, odd-indexed are added.
  v_i16_16 addSubtract(const v_i16_16 &a, const v_i16_16 &b) noexcept;

  // Remainder of the truncating division per component, like operator%: the result has the sign of a.
  v_i16_16 modulo(const v_i16_16 &a, const v_i16_16 &b) noexcept;

  v_i16_16 clamp(const v_i16_16 &v, const v_i16_16 &lower, const v_i16_16 &upper) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index.
  [[nodiscard]] ASizeT argmin(const v_i16_16 &v) noexcept;
  [[nodiscard]] ASizeT argmax(const v_i16_16 &v) noexcept;

  // The tests are bitwise: allTrue needs all bits of the tested components set, anyTrue any bit, allFalse none and
  // anyFalse not all. Comparison masks set all or none of a component's bits.
  [[nodiscard]] bool anyTrue(const v_i16_16 &v) noexcept;
  [[nodiscard]] bool anyFalse(const v_i16_16 &v) noexcept;
  [[nodiscard]] bool allTrue(const v_i16_16 &v) noexcept;
  [[nodiscard]] bool allFalse(const v_i16_16 &v) noexcept;
}
