#include "vectorization/v_i32_2/accessors.h"

#include "vectorization/v_i32_4/accessors.h"
#include "vectorization/v_i32_4/blends.h"
#include "vectorization/v_i32_4/operators.h"

#include <cassert>

namespace vectorization {
  template <>
  v_i32_2::ValueType component<VectorIndices::X>(const v_i32_2 &vector) noexcept {
    return component<VectorIndices::X>(v_i32_4(vector.components));
  }

  template <>
  v_i32_2::ValueType component<VectorIndices::Y>(const v_i32_2 &vector) noexcept {
    return component<VectorIndices::Y>(v_i32_4(vector.components));
  }

  v_i32_2::ValueType x(const v_i32_2 &vector) noexcept {
    return x(v_i32_4(vector.components));
  }

  v_i32_2::ValueType y(const v_i32_2 &vector) noexcept {
    return y(v_i32_4(vector.components));
  }

  v_i32_2::ValueType x1(const v_i32_2 &vector) noexcept {
    return x(v_i32_4(vector.components));
  }

  v_i32_2::ValueType x2(const v_i32_2 &vector) noexcept {
    return y(v_i32_4(vector.components));
  }

  template <>
  v_i32_2 replaceComponent<VectorIndices::X>(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::X>(v_i32_4(vector.components), scalar).components;
  }

  template <>
  v_i32_2 replaceComponent<VectorIndices::Y>(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Y>(v_i32_4(vector.components), scalar).components;
  }

  v_i32_2 replaceX(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceX(v_i32_4(vector.components), scalar).components;
  }

  v_i32_2 replaceY(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceY(v_i32_4(vector.components), scalar).components;
  }

  v_i32_2 replaceX1(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceX(v_i32_4(vector.components), scalar).components;
  }

  v_i32_2 replaceX2(const v_i32_2 &vector, const v_i32_2::ValueType scalar) noexcept {
    return replaceY(v_i32_4(vector.components), scalar).components;
  }

  v_i32_2 replaceComponent(const v_i32_2 &vector, const v_i32_2 &replacement, const ASizeT index) noexcept {
    assert(index < v_i32_2::SIZE);
    // the lane whose index equals index, as a mask
    const v_i32_4 indices(
        static_cast<Int_32>(VectorIndices::X), static_cast<Int_32>(VectorIndices::Y),
        static_cast<Int_32>(VectorIndices::Z), static_cast<Int_32>(VectorIndices::W)
    );
    return blendMasked(
               v_i32_4(vector.components), v_i32_4(replacement.components),
               indices == v_i32_4(static_cast<Int_32>(index))
    )
        .components;
  }

  v_i32_2 replaceComponent(const v_i32_2 &vector, const v_i32_2::ValueType replacement, const ASizeT index) noexcept {
    return replaceComponent(vector, v_i32_2(replacement), index);
  }
}
