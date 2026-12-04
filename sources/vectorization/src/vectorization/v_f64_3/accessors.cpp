#include "vectorization/v_f64_3/accessors.h"

#include "vectorization/v_f64_4/accessors.h"

#include <cassert>

namespace vectorization {
  template <>
  v_f64_3::ValueType component<VectorIndices::X>(const v_f64_3 &vector) noexcept {
    return component<VectorIndices::X>(v_f64_4(vector.components));
  }

  template <>
  v_f64_3::ValueType component<VectorIndices::Y>(const v_f64_3 &vector) noexcept {
    return component<VectorIndices::Y>(v_f64_4(vector.components));
  }

  template <>
  v_f64_3::ValueType component<VectorIndices::Z>(const v_f64_3 &vector) noexcept {
    return component<VectorIndices::Z>(v_f64_4(vector.components));
  }

  v_f64_3::ValueType x(const v_f64_3 &vector) noexcept {
    return x(v_f64_4(vector.components));
  }

  v_f64_3::ValueType y(const v_f64_3 &vector) noexcept {
    return y(v_f64_4(vector.components));
  }

  v_f64_3::ValueType z(const v_f64_3 &vector) noexcept {
    return z(v_f64_4(vector.components));
  }

  v_f64_3::ValueType x1(const v_f64_3 &vector) noexcept {
    return x1(v_f64_4(vector.components));
  }

  v_f64_3::ValueType x2(const v_f64_3 &vector) noexcept {
    return x2(v_f64_4(vector.components));
  }

  v_f64_3::ValueType x3(const v_f64_3 &vector) noexcept {
    return x3(v_f64_4(vector.components));
  }

  template <>
  v_f64_3 replaceComponent<VectorIndices::X>(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::X>(v_f64_4(vector.components), scalar).components;
  }

  template <>
  v_f64_3 replaceComponent<VectorIndices::Y>(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Y>(v_f64_4(vector.components), scalar).components;
  }

  template <>
  v_f64_3 replaceComponent<VectorIndices::Z>(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Z>(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceX(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceX(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceY(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceY(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceZ(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceZ(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceX1(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceX1(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceX2(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceX2(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceX3(const v_f64_3 &vector, const v_f64_3::ValueType scalar) noexcept {
    return replaceX3(v_f64_4(vector.components), scalar).components;
  }

  v_f64_3 replaceComponent(const v_f64_3 &vector, const v_f64_3 &replacement, const ASizeT index) noexcept {
    assert(index < v_f64_3::SIZE);
    return replaceComponent(v_f64_4(vector.components), v_f64_4(replacement.components), index).components;
  }

  v_f64_3 replaceComponent(const v_f64_3 &vector, const v_f64_3::ValueType replacement, const ASizeT index) noexcept {
    assert(index < v_f64_3::SIZE);
    return replaceComponent(v_f64_4(vector.components), replacement, index).components;
  }
}
