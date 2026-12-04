#pragma once

#include "type.h"

namespace vectorization {

  template <ASizeT Index>
  [[nodiscard]] v_f64_4::ValueType component(const v_f64_4 &v) noexcept;

  template <>
  [[nodiscard]] v_f64_4::ValueType component<VectorIndices::X>(const v_f64_4 &v) noexcept;

  template <>
  [[nodiscard]] v_f64_4::ValueType component<VectorIndices::Y>(const v_f64_4 &v) noexcept;

  template <>
  [[nodiscard]] v_f64_4::ValueType component<VectorIndices::Z>(const v_f64_4 &v) noexcept;

  template <>
  [[nodiscard]] v_f64_4::ValueType component<VectorIndices::W>(const v_f64_4 &v) noexcept;

  [[nodiscard]] v_f64_4::ValueType x(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType y(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType z(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType w(const v_f64_4 &v) noexcept;

  template <ASizeT Index>
  v_f64_4 replaceComponent(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  template <>
  v_f64_4 replaceComponent<VectorIndices::X>(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  template <>
  v_f64_4 replaceComponent<VectorIndices::Y>(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  template <>
  v_f64_4 replaceComponent<VectorIndices::Z>(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  template <>
  v_f64_4 replaceComponent<VectorIndices::W>(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  v_f64_4 replaceX(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceY(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceZ(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceW(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  [[nodiscard]] v_f64_4::ValueType x1(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType x2(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType x3(const v_f64_4 &v) noexcept;
  [[nodiscard]] v_f64_4::ValueType x4(const v_f64_4 &v) noexcept;

  v_f64_4 replaceX1(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceX2(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceX3(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;
  v_f64_4 replaceX4(const v_f64_4 &v, v_f64_4::ValueType s) noexcept;

  // The lane index (X to W) of v replaced by the same lane of replacement, or by the scalar
  v_f64_4 replaceComponent(const v_f64_4 &v, const v_f64_4 &replacement, ASizeT index) noexcept;
  v_f64_4 replaceComponent(const v_f64_4 &v, v_f64_4::ValueType replacement, ASizeT index) noexcept;
}
