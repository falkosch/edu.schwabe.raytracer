#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/accessors/component_256i.h"
#include "vectorization/accessors/replace_component_256i.h"
#else
#include "vectorization/v_ui8_16/accessors.h"
#endif

namespace vectorization {
  // The lanes x1 to x16
  v_ui8_32::HalfVectorType lowerHalf(const v_ui8_32 &v) noexcept;
  // The lanes x17 to x32
  v_ui8_32::HalfVectorType upperHalf(const v_ui8_32 &v) noexcept;

  template <ASizeT Index>
  [[nodiscard]] v_ui8_32::ValueType component(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return static_cast<v_ui8_32::ValueType>(component8<Index>(v.components));
#else
    if constexpr (Index < v_ui8_32::HALF_SIZE) {
      return component<Index>(lowerHalf(v));
    } else {
      return component<Index - v_ui8_32::HALF_SIZE>(upperHalf(v));
    }
#endif
  }

  [[nodiscard]] v_ui8_32::ValueType x1(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x2(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x3(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x4(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x5(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x6(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x7(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x8(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x9(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x10(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x11(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x12(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x13(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x14(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x15(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x16(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x17(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x18(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x19(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x20(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x21(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x22(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x23(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x24(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x25(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x26(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x27(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x28(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x29(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x30(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x31(const v_ui8_32 &v) noexcept;
  [[nodiscard]] v_ui8_32::ValueType x32(const v_ui8_32 &v) noexcept;

  template <ASizeT Index>
  v_ui8_32 replaceComponent(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent8<Index>(v.components, static_cast<Int_8>(s));
#else
    if constexpr (Index < v_ui8_32::HALF_SIZE) {
      return v_ui8_32(replaceComponent<Index>(lowerHalf(v), s), upperHalf(v));
    } else {
      return v_ui8_32(lowerHalf(v), replaceComponent<Index - v_ui8_32::HALF_SIZE>(upperHalf(v), s));
    }
#endif
  }

  v_ui8_32 replaceX1(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX2(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX3(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX4(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX5(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX6(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX7(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX8(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX9(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX10(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX11(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX12(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX13(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX14(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX15(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX16(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX17(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX18(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX19(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX20(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX21(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX22(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX23(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX24(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX25(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX26(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX27(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX28(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX29(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX30(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX31(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
  v_ui8_32 replaceX32(const v_ui8_32 &v, v_ui8_32::ValueType s) noexcept;
}
