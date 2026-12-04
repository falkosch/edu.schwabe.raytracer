#pragma once

#include "type.h"

#include "vectorization/accessors/component_128i.h"
#include "vectorization/accessors/replace_component_128i.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] v_ui16_8::ValueType component(const v_ui16_8 &v) noexcept {
    return static_cast<v_ui16_8::ValueType>(component16<Index>(v.components));
  }

  [[nodiscard]] v_ui16_8::ValueType x1(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x2(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x3(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x4(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x5(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x6(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x7(const v_ui16_8 &v) noexcept;
  [[nodiscard]] v_ui16_8::ValueType x8(const v_ui16_8 &v) noexcept;

  template <ASizeT Index>
  v_ui16_8 replaceComponent(const v_ui16_8 &v, const v_ui16_8::ValueType s) noexcept {
    return replaceComponent16<Index>(v.components, static_cast<Int_16>(s));
  }

  v_ui16_8 replaceX1(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX2(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX3(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX4(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX5(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX6(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX7(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
  v_ui16_8 replaceX8(const v_ui16_8 &v, v_ui16_8::ValueType s) noexcept;
}
