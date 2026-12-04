#pragma once

#include "type.h"

#include "vectorization/accessors/component_128i.h"
#include "vectorization/accessors/replace_component_128i.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] v_ui8_16::ValueType component(const v_ui8_16 &v) noexcept {
    return static_cast<v_ui8_16::ValueType>(component8<Index>(v.components));
  }

  [[nodiscard]] v_ui8_16::ValueType x1(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x2(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x3(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x4(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x5(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x6(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x7(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x8(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x9(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x10(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x11(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x12(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x13(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x14(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x15(const v_ui8_16 &v) noexcept;
  [[nodiscard]] v_ui8_16::ValueType x16(const v_ui8_16 &v) noexcept;

  template <ASizeT Index>
  v_ui8_16 replaceComponent(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent8<Index>(v.components, static_cast<Int_8>(s));
  }

  v_ui8_16 replaceX1(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX2(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX3(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX4(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX5(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX6(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX7(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX8(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX9(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX10(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX11(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX12(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX13(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX14(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX15(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
  v_ui8_16 replaceX16(const v_ui8_16 &v, v_ui8_16::ValueType s) noexcept;
}
