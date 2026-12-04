#include "vectorization/v_ui8_32/accessors.h"

namespace vectorization {
  v_ui8_32::HalfVectorType lowerHalf(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_castsi256_si128(v.components);
#else
    return v.components.lo;
#endif
  }

  v_ui8_32::HalfVectorType upperHalf(const v_ui8_32 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return _mm256_extractf128_si256(v.components, 1);
#else
    return v.components.hi;
#endif
  }

  // clang-format off
  v_ui8_32::ValueType x1(const v_ui8_32 &v) noexcept { return component<VectorIndices::X1>(v); }
  v_ui8_32::ValueType x2(const v_ui8_32 &v) noexcept { return component<VectorIndices::X2>(v); }
  v_ui8_32::ValueType x3(const v_ui8_32 &v) noexcept { return component<VectorIndices::X3>(v); }
  v_ui8_32::ValueType x4(const v_ui8_32 &v) noexcept { return component<VectorIndices::X4>(v); }
  v_ui8_32::ValueType x5(const v_ui8_32 &v) noexcept { return component<VectorIndices::X5>(v); }
  v_ui8_32::ValueType x6(const v_ui8_32 &v) noexcept { return component<VectorIndices::X6>(v); }
  v_ui8_32::ValueType x7(const v_ui8_32 &v) noexcept { return component<VectorIndices::X7>(v); }
  v_ui8_32::ValueType x8(const v_ui8_32 &v) noexcept { return component<VectorIndices::X8>(v); }
  v_ui8_32::ValueType x9(const v_ui8_32 &v) noexcept { return component<VectorIndices::X9>(v); }
  v_ui8_32::ValueType x10(const v_ui8_32 &v) noexcept { return component<VectorIndices::X10>(v); }
  v_ui8_32::ValueType x11(const v_ui8_32 &v) noexcept { return component<VectorIndices::X11>(v); }
  v_ui8_32::ValueType x12(const v_ui8_32 &v) noexcept { return component<VectorIndices::X12>(v); }
  v_ui8_32::ValueType x13(const v_ui8_32 &v) noexcept { return component<VectorIndices::X13>(v); }
  v_ui8_32::ValueType x14(const v_ui8_32 &v) noexcept { return component<VectorIndices::X14>(v); }
  v_ui8_32::ValueType x15(const v_ui8_32 &v) noexcept { return component<VectorIndices::X15>(v); }
  v_ui8_32::ValueType x16(const v_ui8_32 &v) noexcept { return component<VectorIndices::X16>(v); }
  v_ui8_32::ValueType x17(const v_ui8_32 &v) noexcept { return component<VectorIndices::X17>(v); }
  v_ui8_32::ValueType x18(const v_ui8_32 &v) noexcept { return component<VectorIndices::X18>(v); }
  v_ui8_32::ValueType x19(const v_ui8_32 &v) noexcept { return component<VectorIndices::X19>(v); }
  v_ui8_32::ValueType x20(const v_ui8_32 &v) noexcept { return component<VectorIndices::X20>(v); }
  v_ui8_32::ValueType x21(const v_ui8_32 &v) noexcept { return component<VectorIndices::X21>(v); }
  v_ui8_32::ValueType x22(const v_ui8_32 &v) noexcept { return component<VectorIndices::X22>(v); }
  v_ui8_32::ValueType x23(const v_ui8_32 &v) noexcept { return component<VectorIndices::X23>(v); }
  v_ui8_32::ValueType x24(const v_ui8_32 &v) noexcept { return component<VectorIndices::X24>(v); }
  v_ui8_32::ValueType x25(const v_ui8_32 &v) noexcept { return component<VectorIndices::X25>(v); }
  v_ui8_32::ValueType x26(const v_ui8_32 &v) noexcept { return component<VectorIndices::X26>(v); }
  v_ui8_32::ValueType x27(const v_ui8_32 &v) noexcept { return component<VectorIndices::X27>(v); }
  v_ui8_32::ValueType x28(const v_ui8_32 &v) noexcept { return component<VectorIndices::X28>(v); }
  v_ui8_32::ValueType x29(const v_ui8_32 &v) noexcept { return component<VectorIndices::X29>(v); }
  v_ui8_32::ValueType x30(const v_ui8_32 &v) noexcept { return component<VectorIndices::X30>(v); }
  v_ui8_32::ValueType x31(const v_ui8_32 &v) noexcept { return component<VectorIndices::X31>(v); }
  v_ui8_32::ValueType x32(const v_ui8_32 &v) noexcept { return component<VectorIndices::X32>(v); }
  // clang-format on

  v_ui8_32 replaceX1(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X1>(v, s);
  }
  v_ui8_32 replaceX2(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X2>(v, s);
  }
  v_ui8_32 replaceX3(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X3>(v, s);
  }
  v_ui8_32 replaceX4(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X4>(v, s);
  }
  v_ui8_32 replaceX5(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X5>(v, s);
  }
  v_ui8_32 replaceX6(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X6>(v, s);
  }
  v_ui8_32 replaceX7(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X7>(v, s);
  }
  v_ui8_32 replaceX8(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X8>(v, s);
  }
  v_ui8_32 replaceX9(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X9>(v, s);
  }
  v_ui8_32 replaceX10(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X10>(v, s);
  }
  v_ui8_32 replaceX11(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X11>(v, s);
  }
  v_ui8_32 replaceX12(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X12>(v, s);
  }
  v_ui8_32 replaceX13(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X13>(v, s);
  }
  v_ui8_32 replaceX14(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X14>(v, s);
  }
  v_ui8_32 replaceX15(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X15>(v, s);
  }
  v_ui8_32 replaceX16(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X16>(v, s);
  }
  v_ui8_32 replaceX17(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X17>(v, s);
  }
  v_ui8_32 replaceX18(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X18>(v, s);
  }
  v_ui8_32 replaceX19(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X19>(v, s);
  }
  v_ui8_32 replaceX20(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X20>(v, s);
  }
  v_ui8_32 replaceX21(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X21>(v, s);
  }
  v_ui8_32 replaceX22(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X22>(v, s);
  }
  v_ui8_32 replaceX23(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X23>(v, s);
  }
  v_ui8_32 replaceX24(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X24>(v, s);
  }
  v_ui8_32 replaceX25(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X25>(v, s);
  }
  v_ui8_32 replaceX26(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X26>(v, s);
  }
  v_ui8_32 replaceX27(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X27>(v, s);
  }
  v_ui8_32 replaceX28(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X28>(v, s);
  }
  v_ui8_32 replaceX29(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X29>(v, s);
  }
  v_ui8_32 replaceX30(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X30>(v, s);
  }
  v_ui8_32 replaceX31(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X31>(v, s);
  }
  v_ui8_32 replaceX32(const v_ui8_32 &v, const v_ui8_32::ValueType s) noexcept {
    return replaceComponent<VectorIndices::X32>(v, s);
  }
}
