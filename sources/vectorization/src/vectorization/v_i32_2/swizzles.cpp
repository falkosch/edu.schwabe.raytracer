#include "vectorization/v_i32_2/swizzles.h"

namespace vectorization {
  v_i32_2 xx(const v_i32_2 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X>(v);
  }

  v_i32_2 yx(const v_i32_2 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::X>(v);
  }

  v_i32_2 yy(const v_i32_2 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y>(v);
  }
}
