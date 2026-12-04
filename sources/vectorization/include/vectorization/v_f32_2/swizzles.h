#pragma once

#include "type.h"
#include "vectorization/swizzles.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y>
  // generic swizzle
  v_f32_2 swizzle(const v_f32_2 &v) noexcept {
    static_assert(X < v_f32_2::SIZE, "Index X is out of range");
    static_assert(Y < v_f32_2::SIZE, "Index Y is out of range");
    return swizzle<X, Y, VectorIndices::Z, VectorIndices::W>(v.components);
  }

  v_f32_2 xx(const v_f32_2 &v) noexcept;

  v_f32_2 yx(const v_f32_2 &v) noexcept;

  v_f32_2 yy(const v_f32_2 &v) noexcept;
}
