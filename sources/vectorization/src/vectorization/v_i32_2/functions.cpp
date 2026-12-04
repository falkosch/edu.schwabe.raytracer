#include "vectorization/v_i32_2/functions.h"

#include "vectorization/v_i32_2/accessors.h"
#include "vectorization/v_i32_2/operators.h"
#include "vectorization/v_i32_2/swizzles.h"

#include "vectorization/v_i32_4/functions.h"
#include "vectorization/v_i32_4/swizzles.h"

namespace vectorization {
  v_i32_2 min(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return min(v_i32_4(a.components), v_i32_4(b.components)).components;
  }

  v_i32_2 minv(const v_i32_2 &v) noexcept {
    return min(v, yx(v));
  }

  v_i32_2::ValueType min(const v_i32_2 &v) noexcept {
    return x(minv(v));
  }

  v_i32_2 max(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return max(v_i32_4(a.components), v_i32_4(b.components)).components;
  }

  v_i32_2 maxv(const v_i32_2 &v) noexcept {
    return max(v, yx(v));
  }

  v_i32_2::ValueType max(const v_i32_2 &v) noexcept {
    return x(maxv(v));
  }

  v_i32_2 horizontalSumv(const v_i32_2 &v) noexcept {
    return v + yx(v);
  }

  v_i32_2::ValueType horizontalSum(const v_i32_2 &v) noexcept {
    return x(horizontalSumv(v));
  }

  v_i32_2 dotv(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return horizontalSumv(a * b);
  }

  v_i32_2::ValueType dot(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return x(dotv(a, b));
  }

  v_i32_2 lengthv(const v_i32_2 &v) noexcept {
    return horizontalSumv(abs(v));
  }

  v_i32_2::ValueType length(const v_i32_2 &v) noexcept {
    return x(lengthv(v));
  }

  v_i32_2 distancev(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return lengthv(a - b);
  }

  v_i32_2::ValueType distance(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return x(distancev(a, b));
  }

  v_i32_2 multiplyAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return multiplyAdd(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 multiplySub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return multiplySub(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 multiplyAddSub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return multiplyAddSub(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 multiplySubAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return multiplySubAdd(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 negativeMultiplyAdd(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return negativeMultiplyAdd(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 negativeMultiplySub(const v_i32_2 &a, const v_i32_2 &b, const v_i32_2 &c) noexcept {
    return negativeMultiplySub(v_i32_4(a.components), v_i32_4(b.components), v_i32_4(c.components)).components;
  }

  v_i32_2 addSubtract(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return addSubtract(v_i32_4(a.components), v_i32_4(b.components)).components;
  }

  v_i32_2 sqr(const v_i32_2 &v) noexcept {
    return sqr(v_i32_4(v.components)).components;
  }

  v_i32_2 modulo(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return a % b;
  }

  v_i32_2 clamp(const v_i32_2 &v, const v_i32_2 &lower, const v_i32_2 &upper) noexcept {
    return clamp(v_i32_4(v.components), v_i32_4(lower.components), v_i32_4(upper.components)).components;
  }

  ASizeT argmin(const v_i32_2 &v) noexcept {
    return x(v) < y(v) ? VectorIndices::X : VectorIndices::Y;
  }

  ASizeT argmax(const v_i32_2 &v) noexcept {
    return x(v) > y(v) ? VectorIndices::X : VectorIndices::Y;
  }

  bool anyTrue(const v_i32_2 &v) noexcept {
    return anyTrue(
        swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v_i32_4(v.components))
    );
  }

  bool anyFalse(const v_i32_2 &v) noexcept {
    return anyFalse(
        swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v_i32_4(v.components))
    );
  }

  bool allTrue(const v_i32_2 &v) noexcept {
    return allTrue(
        swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v_i32_4(v.components))
    );
  }

  bool allFalse(const v_i32_2 &v) noexcept {
    return allFalse(
        swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v_i32_4(v.components))
    );
  }

  v_i32_2::BoolType isNegative(const v_i32_2 &v) noexcept {
    return isNegative(v_i32_4(v.components)) & static_cast<v_i32_2::BoolType>(VectorBits::X | VectorBits::Y);
  }

  v_i32_2 abs(const v_i32_2 &v) noexcept {
    return abs(v_i32_4(v.components)).components;
  }

  v_i32_2 andnot(const v_i32_2 &a, const v_i32_2 &b) noexcept {
    return andnot(v_i32_4(a.components), v_i32_4(b.components)).components;
  }
}
