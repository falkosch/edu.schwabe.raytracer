#include "vectorization/v_ui64_3/functions.h"

#include "vectorization/v_ui64_3/operators.h"

#include "vectorization/v_ui64_4/functions.h"

namespace vectorization {
  v_ui64_3 min(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return min(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3 minv(const v_ui64_3 &v) noexcept {
    return min3v(v_ui64_4(v.components)).components;
  }

  v_ui64_3::ValueType min(const v_ui64_3 &v) noexcept {
    return min3(v_ui64_4(v.components));
  }

  v_ui64_3 max(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return max(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3 maxv(const v_ui64_3 &v) noexcept {
    return max3v(v_ui64_4(v.components)).components;
  }

  v_ui64_3::ValueType max(const v_ui64_3 &v) noexcept {
    return max3(v_ui64_4(v.components));
  }

  v_ui64_3 horizontalSumv(const v_ui64_3 &v) noexcept {
    return horizontalSum3v(v_ui64_4(v.components)).components;
  }

  v_ui64_3::ValueType horizontalSum(const v_ui64_3 &v) noexcept {
    return horizontalSum3(v_ui64_4(v.components));
  }

  v_ui64_3 dotv(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return dot3v(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3::ValueType dot(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return dot3(v_ui64_4(a.components), v_ui64_4(b.components));
  }

  v_ui64_3 lengthv(const v_ui64_3 &v) noexcept {
    return length3v(v_ui64_4(v.components)).components;
  }

  v_ui64_3::ValueType length(const v_ui64_3 &v) noexcept {
    return length3(v_ui64_4(v.components));
  }

  v_ui64_3 distancev(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return distance3v(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3::ValueType distance(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return distance3(v_ui64_4(a.components), v_ui64_4(b.components));
  }

  v_ui64_3 multiplyAdd(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return multiplyAdd(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 multiplySub(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return multiplySub(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 multiplyAddSub(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return multiplyAddSub(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 multiplySubAdd(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return multiplySubAdd(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 negativeMultiplyAdd(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return negativeMultiplyAdd(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 negativeMultiplySub(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &c) noexcept {
    return negativeMultiplySub(v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(c.components)).components;
  }

  v_ui64_3 addSubtract(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return addSubtract(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3 sqr(const v_ui64_3 &v) noexcept {
    return sqr(v_ui64_4(v.components)).components;
  }

  v_ui64_3 modulo(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return a % b;
  }

  v_ui64_3 clamp(const v_ui64_3 &v, const v_ui64_3 &lower, const v_ui64_3 &upper) noexcept {
    return clamp(v_ui64_4(v.components), v_ui64_4(lower.components), v_ui64_4(upper.components)).components;
  }

  ASizeT argmin(const v_ui64_3 &v) noexcept {
    return argmin3(v_ui64_4(v.components));
  }

  ASizeT argmax(const v_ui64_3 &v) noexcept {
    return argmax3(v_ui64_4(v.components));
  }

  bool anyTrue(const v_ui64_3 &v) noexcept {
    return anyTrue3(v_ui64_4(v.components));
  }

  bool anyFalse(const v_ui64_3 &v) noexcept {
    return anyFalse3(v_ui64_4(v.components));
  }

  bool allTrue(const v_ui64_3 &v) noexcept {
    return allTrue3(v_ui64_4(v.components));
  }

  bool allFalse(const v_ui64_3 &v) noexcept {
    return allFalse3(v_ui64_4(v.components));
  }

  v_ui64_3 andnot(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return andnot(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }
}
