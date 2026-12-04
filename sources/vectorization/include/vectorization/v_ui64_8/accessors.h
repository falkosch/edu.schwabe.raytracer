#pragma once

#include "type.h"

#include "vectorization/v_ui64_4/accessors.h"

namespace vectorization {
  // The lanes x1 to x4
  v_ui64_8::HalfVectorType lowerHalf(const v_ui64_8 &v) noexcept;
  // The lanes x5 to x8
  v_ui64_8::HalfVectorType upperHalf(const v_ui64_8 &v) noexcept;

  template <ASizeT Index>
  [[nodiscard]] v_ui64_8::ValueType component(const v_ui64_8 &v) noexcept {
    if constexpr (Index < v_ui64_8::HALF_SIZE) {
      return component<Index>(lowerHalf(v));
    } else {
      return component<Index - v_ui64_8::HALF_SIZE>(upperHalf(v));
    }
  }

  [[nodiscard]] v_ui64_8::ValueType x1(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x2(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x3(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x4(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x5(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x6(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x7(const v_ui64_8 &v) noexcept;
  [[nodiscard]] v_ui64_8::ValueType x8(const v_ui64_8 &v) noexcept;

  template <ASizeT Index>
  v_ui64_8 replaceComponent(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    if constexpr (Index < v_ui64_8::HALF_SIZE) {
      return v_ui64_8(replaceComponent<Index>(lowerHalf(v), s), upperHalf(v));
    } else {
      return v_ui64_8(lowerHalf(v), replaceComponent<Index - v_ui64_8::HALF_SIZE>(upperHalf(v), s));
    }
  }

  v_ui64_8 replaceX1(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX2(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX3(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX4(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX5(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX6(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX7(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
  v_ui64_8 replaceX8(const v_ui64_8 &v, v_ui64_8::ValueType s) noexcept;
}
