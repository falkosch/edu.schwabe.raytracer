#include "vectorization/v_i64_3/accessors.h"

#include "vectorization/v_i64_4/accessors.h"
#include "vectorization/v_i64_4/blends.h"
#include "vectorization/v_i64_4/operators.h"

#include <cassert>

namespace vectorization {
  template <>
  v_i64_3::ValueType component<VectorIndices::X>(const v_i64_3 &vector) noexcept {
    return component<VectorIndices::X>(v_i64_4(vector.components));
  }

  template <>
  v_i64_3::ValueType component<VectorIndices::Y>(const v_i64_3 &vector) noexcept {
    return component<VectorIndices::Y>(v_i64_4(vector.components));
  }

  template <>
  v_i64_3::ValueType component<VectorIndices::Z>(const v_i64_3 &vector) noexcept {
    return component<VectorIndices::Z>(v_i64_4(vector.components));
  }

  v_i64_3::ValueType x(const v_i64_3 &vector) noexcept {
    return x(v_i64_4(vector.components));
  }

  v_i64_3::ValueType y(const v_i64_3 &vector) noexcept {
    return y(v_i64_4(vector.components));
  }

  v_i64_3::ValueType z(const v_i64_3 &vector) noexcept {
    return z(v_i64_4(vector.components));
  }

  v_i64_3::ValueType x1(const v_i64_3 &vector) noexcept {
    return x(v_i64_4(vector.components));
  }

  v_i64_3::ValueType x2(const v_i64_3 &vector) noexcept {
    return y(v_i64_4(vector.components));
  }

  v_i64_3::ValueType x3(const v_i64_3 &vector) noexcept {
    return z(v_i64_4(vector.components));
  }

  template <>
  v_i64_3 replaceComponent<VectorIndices::X>(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::X>(v_i64_4(vector.components), scalar).components;
  }

  template <>
  v_i64_3 replaceComponent<VectorIndices::Y>(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Y>(v_i64_4(vector.components), scalar).components;
  }

  template <>
  v_i64_3 replaceComponent<VectorIndices::Z>(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Z>(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceX(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceX(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceY(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceY(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceZ(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceZ(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceX1(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceX(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceX2(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceY(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceX3(const v_i64_3 &vector, const v_i64_3::ValueType scalar) noexcept {
    return replaceZ(v_i64_4(vector.components), scalar).components;
  }

  v_i64_3 replaceComponent(const v_i64_3 &vector, const v_i64_3 &replacement, const ASizeT index) noexcept {
    assert(index < v_i64_3::SIZE);
    // the lane whose index equals index, as a mask
    const v_i64_4 indices(
        static_cast<Int_64>(VectorIndices::X), static_cast<Int_64>(VectorIndices::Y),
        static_cast<Int_64>(VectorIndices::Z), static_cast<Int_64>(VectorIndices::W)
    );
    return blendMasked(
               v_i64_4(vector.components), v_i64_4(replacement.components),
               indices == v_i64_4(static_cast<Int_64>(index))
    )
        .components;
  }

  v_i64_3 replaceComponent(const v_i64_3 &vector, const v_i64_3::ValueType replacement, const ASizeT index) noexcept {
    return replaceComponent(vector, v_i64_3(replacement), index);
  }
}
