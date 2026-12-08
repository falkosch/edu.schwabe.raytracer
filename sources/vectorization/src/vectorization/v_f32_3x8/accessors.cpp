#include "vectorization/v_f32_3x8.h"

#include <cassert>

namespace vectorization {
  v_f32_3x8::AOSVectorType aos(const v_f32_3x8 &m, const ASizeT lane) noexcept {
    assert(lane < v_f32_3x8::SIZE_SOA);
    return v_f32_3x8::AOSVectorType(m.soaX[lane], m.soaY[lane], m.soaZ[lane]);
  }

  template <>
  v_f32_3x8::SOAVectorType soa<VectorIndices::X>(const v_f32_3x8 &m) noexcept {
    return m.soaX;
  }

  template <>
  v_f32_3x8::SOAVectorType soa<VectorIndices::Y>(const v_f32_3x8 &m) noexcept {
    return m.soaY;
  }

  template <>
  v_f32_3x8::SOAVectorType soa<VectorIndices::Z>(const v_f32_3x8 &m) noexcept {
    return m.soaZ;
  }

  template <>
  void soa<VectorIndices::X>(v_f32_3x8 &m, const v_f32_3x8::SOAVectorType &v) noexcept {
    m.soaX = v;
  }

  template <>
  void soa<VectorIndices::Y>(v_f32_3x8 &m, const v_f32_3x8::SOAVectorType &v) noexcept {
    m.soaY = v;
  }

  template <>
  void soa<VectorIndices::Z>(v_f32_3x8 &m, const v_f32_3x8::SOAVectorType &v) noexcept {
    m.soaZ = v;
  }
}
