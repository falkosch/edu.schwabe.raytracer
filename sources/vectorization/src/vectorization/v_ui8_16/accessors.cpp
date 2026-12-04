#include "vectorization/v_ui8_16/accessors.h"

namespace vectorization {
  // clang-format off
  v_ui8_16::ValueType x1(const v_ui8_16 &v) noexcept { return component<VectorIndices::X1>(v); }
  v_ui8_16::ValueType x2(const v_ui8_16 &v) noexcept { return component<VectorIndices::X2>(v); }
  v_ui8_16::ValueType x3(const v_ui8_16 &v) noexcept { return component<VectorIndices::X3>(v); }
  v_ui8_16::ValueType x4(const v_ui8_16 &v) noexcept { return component<VectorIndices::X4>(v); }
  v_ui8_16::ValueType x5(const v_ui8_16 &v) noexcept { return component<VectorIndices::X5>(v); }
  v_ui8_16::ValueType x6(const v_ui8_16 &v) noexcept { return component<VectorIndices::X6>(v); }
  v_ui8_16::ValueType x7(const v_ui8_16 &v) noexcept { return component<VectorIndices::X7>(v); }
  v_ui8_16::ValueType x8(const v_ui8_16 &v) noexcept { return component<VectorIndices::X8>(v); }
  v_ui8_16::ValueType x9(const v_ui8_16 &v) noexcept { return component<VectorIndices::X9>(v); }
  v_ui8_16::ValueType x10(const v_ui8_16 &v) noexcept { return component<VectorIndices::X10>(v); }
  v_ui8_16::ValueType x11(const v_ui8_16 &v) noexcept { return component<VectorIndices::X11>(v); }
  v_ui8_16::ValueType x12(const v_ui8_16 &v) noexcept { return component<VectorIndices::X12>(v); }
  v_ui8_16::ValueType x13(const v_ui8_16 &v) noexcept { return component<VectorIndices::X13>(v); }
  v_ui8_16::ValueType x14(const v_ui8_16 &v) noexcept { return component<VectorIndices::X14>(v); }
  v_ui8_16::ValueType x15(const v_ui8_16 &v) noexcept { return component<VectorIndices::X15>(v); }
  v_ui8_16::ValueType x16(const v_ui8_16 &v) noexcept { return component<VectorIndices::X16>(v); }
  // clang-format on

  v_ui8_16 replaceX1(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X1>(v, s);
  }
  v_ui8_16 replaceX2(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X2>(v, s);
  }
  v_ui8_16 replaceX3(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X3>(v, s);
  }
  v_ui8_16 replaceX4(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X4>(v, s);
  }
  v_ui8_16 replaceX5(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X5>(v, s);
  }
  v_ui8_16 replaceX6(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X6>(v, s);
  }
  v_ui8_16 replaceX7(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X7>(v, s);
  }
  v_ui8_16 replaceX8(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X8>(v, s);
  }
  v_ui8_16 replaceX9(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X9>(v, s);
  }
  v_ui8_16 replaceX10(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X10>(v, s);
  }
  v_ui8_16 replaceX11(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X11>(v, s);
  }
  v_ui8_16 replaceX12(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X12>(v, s);
  }
  v_ui8_16 replaceX13(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X13>(v, s);
  }
  v_ui8_16 replaceX14(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X14>(v, s);
  }
  v_ui8_16 replaceX15(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X15>(v, s);
  }
  v_ui8_16 replaceX16(const v_ui8_16 &v, const v_ui8_16::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X16>(v, s);
  }
}
