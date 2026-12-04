#pragma once

#include "type.h"

namespace vectorization {
  // All results have 8 bits and wrap around on overflow like the operators, also the sums over the components.

  v_ui8_32 andnot(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 sqr(const v_ui8_32 &v) noexcept;

  v_ui8_32 min(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 minv(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType min(const v_ui8_32 &v) noexcept;

  v_ui8_32 max(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  v_ui8_32 maxv(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType max(const v_ui8_32 &v) noexcept;

  v_ui8_32 horizontalSumv(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType horizontalSum(const v_ui8_32 &v) noexcept;

  v_ui8_32 dotv(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  [[nodiscard]] v_ui8_32::ValueType dot(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  // Integer lengths and distances are Manhattan lengths: the sum of the component values.
  v_ui8_32 lengthv(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType length(const v_ui8_32 &v) noexcept;

  v_ui8_32 distancev(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;
  [[nodiscard]] v_ui8_32::ValueType distance(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  // a * b + c
  v_ui8_32 multiplyAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;
  // a * b - c
  v_ui8_32 multiplySub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;
  // a * b with alternating sub/add of c: even-indexed components subtract, odd-indexed add
  v_ui8_32 multiplyAddSub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;
  // a * b with alternating add/sub of c: even-indexed components add, odd-indexed subtract
  v_ui8_32 multiplySubAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;
  // -(a * b) + c
  v_ui8_32 negativeMultiplyAdd(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;
  // -(a * b) - c
  v_ui8_32 negativeMultiplySub(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &c) noexcept;

  // Alternately subtracts and adds: even-indexed components are subtracted, odd-indexed are added.
  v_ui8_32 addSubtract(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  // Remainder of the division per component, like operator%.
  v_ui8_32 modulo(const v_ui8_32 &a, const v_ui8_32 &b) noexcept;

  v_ui8_32 clamp(const v_ui8_32 &v, const v_ui8_32 &lower, const v_ui8_32 &upper) noexcept;

  // Index of the smallest/largest component; of several equal ones, the highest index.
  [[nodiscard]] ASizeT argmin(const v_ui8_32 &v) noexcept;
  [[nodiscard]] ASizeT argmax(const v_ui8_32 &v) noexcept;

  // The tests are bitwise: allTrue needs all bits of the tested components set, anyTrue any bit, allFalse none and
  // anyFalse not all. Comparison masks set all or none of a component's bits.
  [[nodiscard]] bool anyTrue(const v_ui8_32 &v) noexcept;
  [[nodiscard]] bool anyFalse(const v_ui8_32 &v) noexcept;
  [[nodiscard]] bool allTrue(const v_ui8_32 &v) noexcept;
  [[nodiscard]] bool allFalse(const v_ui8_32 &v) noexcept;
}
