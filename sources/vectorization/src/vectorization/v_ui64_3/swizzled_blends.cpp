#include "vectorization/v_ui64_3/swizzled_blends.h"

namespace vectorization {
  v_ui64_3 xx_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::X, VectorIndices::X, false, false, true>(a, b);
  }

  v_ui64_3 xy_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::Y, VectorIndices::X, false, false, true>(a, b);
  }

  v_ui64_3 xy_y(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::Y, VectorIndices::Y, false, false, true>(a, b);
  }

  v_ui64_3 yz_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::Y, VectorIndices::Z, VectorIndices::X, false, false, true>(a, b);
  }

  v_ui64_3 x_xy(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::X, VectorIndices::X, VectorIndices::Y, false, true, true>(a, b);
  }

  v_ui64_3 z_xy(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, false, true, true>(a, b);
  }
}
