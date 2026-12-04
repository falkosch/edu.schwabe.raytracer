#include "vectorization/v_f64_8/swizzles.h"

namespace vectorization {
  v_f64_8 xxxx(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X, VectorIndices::X>(v);
  }

  v_f64_8 yyyy(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::Y, VectorIndices::Y>(v);
  }

  v_f64_8 zzzz(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::Z, VectorIndices::Z>(v);
  }

  v_f64_8 wwww(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::W, VectorIndices::W, VectorIndices::W, VectorIndices::W>(v);
  }

  v_f64_8 xxyy(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Y, VectorIndices::Y>(v);
  }

  v_f64_8 xyxy(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v);
  }

  v_f64_8 yyww(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::W, VectorIndices::W>(v);
  }

  v_f64_8 zzww(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::W, VectorIndices::W>(v);
  }

  v_f64_8 zwzw(const v_f64_8 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::W, VectorIndices::Z, VectorIndices::W>(v);
  }
}
