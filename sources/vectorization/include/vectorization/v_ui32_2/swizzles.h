#pragma once

#include "type.h"

#include "vectorization/v_ui32_4/swizzles.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y>
  // generic swizzle
  v_ui32_2 swizzle(const v_ui32_2 &v) noexcept {
    static_assert(X < v_ui32_2::SIZE, "Index X is out of range");
    static_assert(Y < v_ui32_2::SIZE, "Index Y is out of range");
    return swizzle<X, Y, VectorIndices::Z, VectorIndices::W>(v_ui32_4(v.components)).components;
  }

  v_ui32_2 xx(const v_ui32_2 &v) noexcept;
  v_ui32_2 yx(const v_ui32_2 &v) noexcept;
  v_ui32_2 yy(const v_ui32_2 &v) noexcept;
}
