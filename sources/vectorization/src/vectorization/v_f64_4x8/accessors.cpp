#include "vectorization/v_f64_4x8.h"

namespace vectorization {
  template <>
  v_f64_4x8::SOAVectorType soa<VectorIndices::X>(const v_f64_4x8 &m) noexcept {
    return m.soaX;
  }

  template <>
  v_f64_4x8::SOAVectorType soa<VectorIndices::Y>(const v_f64_4x8 &m) noexcept {
    return m.soaY;
  }

  template <>
  v_f64_4x8::SOAVectorType soa<VectorIndices::Z>(const v_f64_4x8 &m) noexcept {
    return m.soaZ;
  }

  template <>
  v_f64_4x8::SOAVectorType soa<VectorIndices::W>(const v_f64_4x8 &m) noexcept {
    return m.soaW;
  }

  template <>
  void soa<VectorIndices::X>(v_f64_4x8 &m, const v_f64_4x8::SOAVectorType &v) noexcept {
    m.soaX = v;
  }

  template <>
  void soa<VectorIndices::Y>(v_f64_4x8 &m, const v_f64_4x8::SOAVectorType &v) noexcept {
    m.soaY = v;
  }

  template <>
  void soa<VectorIndices::Z>(v_f64_4x8 &m, const v_f64_4x8::SOAVectorType &v) noexcept {
    m.soaZ = v;
  }

  template <>
  void soa<VectorIndices::W>(v_f64_4x8 &m, const v_f64_4x8::SOAVectorType &v) noexcept {
    m.soaW = v;
  }
}
