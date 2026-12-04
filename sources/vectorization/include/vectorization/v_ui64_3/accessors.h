#pragma once

#include "type.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] v_ui64_3::ValueType component(const v_ui64_3 &vector) noexcept;

  template <>
  [[nodiscard]] v_ui64_3::ValueType component<VectorIndices::X>(const v_ui64_3 &vector) noexcept;

  template <>
  [[nodiscard]] v_ui64_3::ValueType component<VectorIndices::Y>(const v_ui64_3 &vector) noexcept;

  template <>
  [[nodiscard]] v_ui64_3::ValueType component<VectorIndices::Z>(const v_ui64_3 &vector) noexcept;

  [[nodiscard]] v_ui64_3::ValueType x(const v_ui64_3 &vector) noexcept;
  [[nodiscard]] v_ui64_3::ValueType y(const v_ui64_3 &vector) noexcept;
  [[nodiscard]] v_ui64_3::ValueType z(const v_ui64_3 &vector) noexcept;

  [[nodiscard]] v_ui64_3::ValueType x1(const v_ui64_3 &vector) noexcept;
  [[nodiscard]] v_ui64_3::ValueType x2(const v_ui64_3 &vector) noexcept;
  [[nodiscard]] v_ui64_3::ValueType x3(const v_ui64_3 &vector) noexcept;

  template <ASizeT Index>
  v_ui64_3 replaceComponent(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  template <>
  v_ui64_3 replaceComponent<VectorIndices::X>(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  template <>
  v_ui64_3 replaceComponent<VectorIndices::Y>(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  template <>
  v_ui64_3 replaceComponent<VectorIndices::Z>(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  v_ui64_3 replaceX(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;
  v_ui64_3 replaceY(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;
  v_ui64_3 replaceZ(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  v_ui64_3 replaceX1(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;
  v_ui64_3 replaceX2(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;
  v_ui64_3 replaceX3(const v_ui64_3 &vector, v_ui64_3::ValueType scalar) noexcept;

  // index is X, Y or Z
  v_ui64_3 replaceComponent(const v_ui64_3 &vector, const v_ui64_3 &replacement, ASizeT index) noexcept;
  v_ui64_3 replaceComponent(const v_ui64_3 &vector, v_ui64_3::ValueType replacement, ASizeT index) noexcept;
}
