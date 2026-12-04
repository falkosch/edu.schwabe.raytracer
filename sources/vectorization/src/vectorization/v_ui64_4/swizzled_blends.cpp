#include "vectorization/v_ui64_4/swizzled_blends.h"

namespace vectorization {
  v_ui64_4 xy_xy(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
    return swizzledBlend2x2<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(a, b);
  }

  v_ui64_4 zw_zw(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
    return swizzledBlend2x2<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(a, b);
  }
}
