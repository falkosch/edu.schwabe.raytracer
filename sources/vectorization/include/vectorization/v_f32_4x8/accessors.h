#pragma once

#include "type.h"

#include "vectorization/v_f32_4/accessors.h"
#include "vectorization/v_f32_8/accessors.h"

namespace vectorization {
  // The aos vector of the lane Index
  template <ASizeT Index>
  v_f32_4x8::AOSVectorType aos(const v_f32_4x8 &m) noexcept {
    static_assert(Index < v_f32_4x8::SIZE_SOA, "AOS index is out of range");
    return v_f32_4x8::AOSVectorType(
        component<Index>(m.soaX), component<Index>(m.soaY), component<Index>(m.soaZ), component<Index>(m.soaW)
    );
  }

  template <ASizeT Index>
  void aos(v_f32_4x8 &m, const v_f32_4x8::AOSVectorType &v) noexcept {
    static_assert(Index < v_f32_4x8::SIZE_SOA, "AOS index is out of range");
    m.soaX = replaceComponent<Index>(m.soaX, component<VectorIndices::X>(v));
    m.soaY = replaceComponent<Index>(m.soaY, component<VectorIndices::Y>(v));
    m.soaZ = replaceComponent<Index>(m.soaZ, component<VectorIndices::Z>(v));
    m.soaW = replaceComponent<Index>(m.soaW, component<VectorIndices::W>(v));
  }

  // The soa vector of the component Index
  template <ASizeT Index>
  v_f32_4x8::SOAVectorType soa(const v_f32_4x8 &m) noexcept;

  template <>
  v_f32_4x8::SOAVectorType soa<VectorIndices::X>(const v_f32_4x8 &m) noexcept;

  template <>
  v_f32_4x8::SOAVectorType soa<VectorIndices::Y>(const v_f32_4x8 &m) noexcept;

  template <>
  v_f32_4x8::SOAVectorType soa<VectorIndices::Z>(const v_f32_4x8 &m) noexcept;

  template <>
  v_f32_4x8::SOAVectorType soa<VectorIndices::W>(const v_f32_4x8 &m) noexcept;

  template <ASizeT Index>
  void soa(v_f32_4x8 &m, const v_f32_4x8::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::X>(v_f32_4x8 &m, const v_f32_4x8::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::Y>(v_f32_4x8 &m, const v_f32_4x8::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::Z>(v_f32_4x8 &m, const v_f32_4x8::SOAVectorType &v) noexcept;

  template <>
  void soa<VectorIndices::W>(v_f32_4x8 &m, const v_f32_4x8::SOAVectorType &v) noexcept;
}
