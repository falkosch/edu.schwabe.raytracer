#include "vectorization/v_ui32_2/swizzles.h"

namespace vectorization {
  v_ui32_2 xx(const v_ui32_2 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X>(v);
  }

  v_ui32_2 yx(const v_ui32_2 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::X>(v);
  }

  v_ui32_2 yy(const v_ui32_2 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y>(v);
  }
}
