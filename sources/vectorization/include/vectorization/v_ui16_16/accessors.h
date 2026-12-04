#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/accessors/component_256i.h"
#include "vectorization/accessors/replace_component_256i.h"
#else
#include "vectorization/v_ui16_8/accessors.h"
#endif

namespace vectorization {
  // The lanes x1 to x8
  v_ui16_16::HalfVectorType lowerHalf(const v_ui16_16 &v) noexcept;
  // The lanes x9 to x16
  v_ui16_16::HalfVectorType upperHalf(const v_ui16_16 &v) noexcept;

  template <ASizeT Index>
  [[nodiscard]] v_ui16_16::ValueType component(const v_ui16_16 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return static_cast<v_ui16_16::ValueType>(component16<Index>(v.components));
#else
    if constexpr (Index < v_ui16_16::HALF_SIZE) {
      return component<Index>(lowerHalf(v));
    } else {
      return component<Index - v_ui16_16::HALF_SIZE>(upperHalf(v));
    }
#endif
  }

  [[nodiscard]] v_ui16_16::ValueType x1(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x2(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x3(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x4(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x5(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x6(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x7(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x8(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x9(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x10(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x11(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x12(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x13(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x14(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x15(const v_ui16_16 &v) noexcept;
  [[nodiscard]] v_ui16_16::ValueType x16(const v_ui16_16 &v) noexcept;

  template <ASizeT Index>
  v_ui16_16 replaceComponent(const v_ui16_16 &v, const v_ui16_16::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent16<Index>(v.components, static_cast<Int_16>(s));
#else
    if constexpr (Index < v_ui16_16::HALF_SIZE) {
      return v_ui16_16(replaceComponent<Index>(lowerHalf(v), s), upperHalf(v));
    } else {
      return v_ui16_16(lowerHalf(v), replaceComponent<Index - v_ui16_16::HALF_SIZE>(upperHalf(v), s));
    }
#endif
  }

  v_ui16_16 replaceX1(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX2(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX3(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX4(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX5(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX6(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX7(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX8(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX9(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX10(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX11(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX12(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX13(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX14(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX15(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
  v_ui16_16 replaceX16(const v_ui16_16 &v, v_ui16_16::ValueType s) noexcept;
}
