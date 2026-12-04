#include "vectorization/v_ui64_8/accessors.h"

namespace vectorization {
  v_ui64_8::HalfVectorType lowerHalf(const v_ui64_8 &v) noexcept {
    return v.components.lo;
  }

  v_ui64_8::HalfVectorType upperHalf(const v_ui64_8 &v) noexcept {
    return v.components.hi;
  }

  // clang-format off
  v_ui64_8::ValueType x1(const v_ui64_8 &v) noexcept { return component<VectorIndices::X1>(v); }
  v_ui64_8::ValueType x2(const v_ui64_8 &v) noexcept { return component<VectorIndices::X2>(v); }
  v_ui64_8::ValueType x3(const v_ui64_8 &v) noexcept { return component<VectorIndices::X3>(v); }
  v_ui64_8::ValueType x4(const v_ui64_8 &v) noexcept { return component<VectorIndices::X4>(v); }
  v_ui64_8::ValueType x5(const v_ui64_8 &v) noexcept { return component<VectorIndices::X5>(v); }
  v_ui64_8::ValueType x6(const v_ui64_8 &v) noexcept { return component<VectorIndices::X6>(v); }
  v_ui64_8::ValueType x7(const v_ui64_8 &v) noexcept { return component<VectorIndices::X7>(v); }
  v_ui64_8::ValueType x8(const v_ui64_8 &v) noexcept { return component<VectorIndices::X8>(v); }
  // clang-format on

  v_ui64_8 replaceX1(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X1>(v, s);
  }
  v_ui64_8 replaceX2(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X2>(v, s);
  }
  v_ui64_8 replaceX3(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X3>(v, s);
  }
  v_ui64_8 replaceX4(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X4>(v, s);
  }
  v_ui64_8 replaceX5(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X5>(v, s);
  }
  v_ui64_8 replaceX6(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X6>(v, s);
  }
  v_ui64_8 replaceX7(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X7>(v, s);
  }
  v_ui64_8 replaceX8(const v_ui64_8 &v, const v_ui64_8::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X8>(v, s);
  }
}
