#pragma once

#include "type.h"

#include "vectorization/v_f64_4/accessors.h"

namespace vectorization {
  // The aos vector of the lane Index
  template <ASizeT Index>
  v_f64_3x4::AOSVectorType aos(const v_f64_3x4 &m) noexcept {
    static_assert(Index < v_f64_3x4::SIZE_SOA, "AOS index is out of range");
    return v_f64_3x4::AOSVectorType(component<Index>(m.soaX), component<Index>(m.soaY), component<Index>(m.soaZ));
  }

  template <ASizeT Index>
  void aos(v_f64_3x4 &m, const v_f64_3x4::AOSVectorType &v) noexcept {
    static_assert(Index < v_f64_3x4::SIZE_SOA, "AOS index is out of range");
    m.soaX = replaceComponent<Index>(m.soaX, v[VectorIndices::X]);
    m.soaY = replaceComponent<Index>(m.soaY, v[VectorIndices::Y]);
    m.soaZ = replaceComponent<Index>(m.soaZ, v[VectorIndices::Z]);
  }

  // The aos vector of the lane, for an index that is known only when the code runs
  v_f64_3x4::AOSVectorType aos(const v_f64_3x4 &m, ASizeT lane) noexcept;

  // The soa vector of the component Index
  template <ASizeT Index>
  v_f64_3x4::SOAVectorType soa(const v_f64_3x4 &m) noexcept;

  template <>
  v_f64_3x4::SOAVectorType soa<VectorIndices::X>(const v_f64_3x4 &m) noexcept;

  template <>
  v_f64_3x4::SOAVectorType soa<VectorIndices::Y>(const v_f64_3x4 &m) noexcept;

  template <>
  v_f64_3x4::SOAVectorType soa<VectorIndices::Z>(const v_f64_3x4 &m) noexcept;

  template <ASizeT Index>
  void soa(v_f64_3x4 &m, const v_f64_3x4::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::X>(v_f64_3x4 &m, const v_f64_3x4::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::Y>(v_f64_3x4 &m, const v_f64_3x4::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::Z>(v_f64_3x4 &m, const v_f64_3x4::SOAVectorType &v) noexcept;
}
