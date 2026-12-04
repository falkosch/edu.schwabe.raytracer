#include "vectorization/v_ui32_2/swizzled_blends.h"

namespace vectorization {
  v_ui32_2 x_x(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::X, false, true>(a, b);
  }

  v_ui32_2 x_y(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::Y, false, true>(a, b);
  }

  v_ui32_2 y_x(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return swizzledBlend<VectorIndices::Y, VectorIndices::X, false, true>(a, b);
  }

  v_ui32_2 y_y(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return swizzledBlend<VectorIndices::Y, VectorIndices::Y, false, true>(a, b);
  }
}
