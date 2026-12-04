#include "vectorization/v_ui32_2/accessors.h"

#include "vectorization/v_ui32_4/accessors.h"
#include "vectorization/v_ui32_4/blends.h"
#include "vectorization/v_ui32_4/operators.h"

#include <cassert>

namespace vectorization {
  template <>
  v_ui32_2::ValueType component<VectorIndices::X>(const v_ui32_2 &vector) noexcept {
    return component<VectorIndices::X>(v_ui32_4(vector.components));
  }

  template <>
  v_ui32_2::ValueType component<VectorIndices::Y>(const v_ui32_2 &vector) noexcept {
    return component<VectorIndices::Y>(v_ui32_4(vector.components));
  }

  v_ui32_2::ValueType x(const v_ui32_2 &vector) noexcept {
    return x(v_ui32_4(vector.components));
  }

  v_ui32_2::ValueType y(const v_ui32_2 &vector) noexcept {
    return y(v_ui32_4(vector.components));
  }

  v_ui32_2::ValueType x1(const v_ui32_2 &vector) noexcept {
    return x(v_ui32_4(vector.components));
  }

  v_ui32_2::ValueType x2(const v_ui32_2 &vector) noexcept {
    return y(v_ui32_4(vector.components));
  }

  template <>
  v_ui32_2 replaceComponent<VectorIndices::X>(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::X>(v_ui32_4(vector.components), scalar).components;
  }

  template <>
  v_ui32_2 replaceComponent<VectorIndices::Y>(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Y>(v_ui32_4(vector.components), scalar).components;
  }

  v_ui32_2 replaceX(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceX(v_ui32_4(vector.components), scalar).components;
  }

  v_ui32_2 replaceY(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceY(v_ui32_4(vector.components), scalar).components;
  }

  v_ui32_2 replaceX1(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceX(v_ui32_4(vector.components), scalar).components;
  }

  v_ui32_2 replaceX2(const v_ui32_2 &vector, const v_ui32_2::ValueType scalar) noexcept {
    return replaceY(v_ui32_4(vector.components), scalar).components;
  }

  v_ui32_2 replaceComponent(const v_ui32_2 &vector, const v_ui32_2 &replacement, const ASizeT index) noexcept {
    assert(index < v_ui32_2::SIZE);
    // the lane whose index equals index, as a mask
    const v_ui32_4 indices(
        static_cast<UInt_32>(VectorIndices::X), static_cast<UInt_32>(VectorIndices::Y),
        static_cast<UInt_32>(VectorIndices::Z), static_cast<UInt_32>(VectorIndices::W)
    );
    return blendMasked(
               v_ui32_4(vector.components), v_ui32_4(replacement.components),
               indices == v_ui32_4(static_cast<UInt_32>(index))
    )
        .components;
  }

  v_ui32_2
  replaceComponent(const v_ui32_2 &vector, const v_ui32_2::ValueType replacement, const ASizeT index) noexcept {
    return replaceComponent(vector, v_ui32_2(replacement), index);
  }
}
