#include "vectorization/v_ui32_3/swizzles.h"

namespace vectorization {
  v_ui32_3 xxx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::X>(v);
  }

  v_ui32_3 xxy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Y>(v);
  }

  v_ui32_3 xxz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::X, VectorIndices::Z>(v);
  }

  v_ui32_3 xyx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::X>(v);
  }

  v_ui32_3 xyy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Y>(v);
  }

  v_ui32_3 xzx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::X>(v);
  }

  v_ui32_3 xzy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::Y>(v);
  }

  v_ui32_3 xzz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::X, VectorIndices::Z, VectorIndices::Z>(v);
  }

  v_ui32_3 yxx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::X, VectorIndices::X>(v);
  }

  v_ui32_3 yxy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::X, VectorIndices::Y>(v);
  }

  v_ui32_3 yxz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::X, VectorIndices::Z>(v);
  }

  v_ui32_3 yyx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::X>(v);
  }

  v_ui32_3 yyy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::Y>(v);
  }

  v_ui32_3 yyz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Y, VectorIndices::Z>(v);
  }

  v_ui32_3 yzx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::X>(v);
  }

  v_ui32_3 yzy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::Y>(v);
  }

  v_ui32_3 yzz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Y, VectorIndices::Z, VectorIndices::Z>(v);
  }

  v_ui32_3 zxx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::X, VectorIndices::X>(v);
  }

  v_ui32_3 zxy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::X, VectorIndices::Y>(v);
  }

  v_ui32_3 zxz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::X, VectorIndices::Z>(v);
  }

  v_ui32_3 zyx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::X>(v);
  }

  v_ui32_3 zyy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::Y>(v);
  }

  v_ui32_3 zyz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Y, VectorIndices::Z>(v);
  }

  v_ui32_3 zzx(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::X>(v);
  }

  v_ui32_3 zzy(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::Y>(v);
  }

  v_ui32_3 zzz(const v_ui32_3 &v) noexcept {
    return swizzle<VectorIndices::Z, VectorIndices::Z, VectorIndices::Z>(v);
  }
}
