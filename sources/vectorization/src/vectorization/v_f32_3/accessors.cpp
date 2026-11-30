#include "vectorization/v_f32_3/accessors.h"

#include "vectorization/accessors/component_128s.h"
#include "vectorization/accessors/replace_component_128s.h"

#include <cassert>

namespace vectorization {
  template <>
  v_f32_3::ValueType component<VectorIndices::X>(const v_f32_3 &vector) noexcept {
    return component<VectorIndices::X>(vector.components);
  }

  template <>
  v_f32_3::ValueType component<VectorIndices::Y>(const v_f32_3 &vector) noexcept {
    return component<VectorIndices::Y>(vector.components);
  }

  template <>
  v_f32_3::ValueType component<VectorIndices::Z>(const v_f32_3 &vector) noexcept {
    return component<VectorIndices::Z>(vector.components);
  }

  v_f32_3::ValueType x(const v_f32_3 &vector) noexcept {
    return x(vector.components);
  }

  v_f32_3::ValueType y(const v_f32_3 &vector) noexcept {
    return y(vector.components);
  }

  v_f32_3::ValueType z(const v_f32_3 &vector) noexcept {
    return z(vector.components);
  }

  v_f32_3::ValueType x1(const v_f32_3 &vector) noexcept {
    return x1(vector.components);
  }

  v_f32_3::ValueType x2(const v_f32_3 &vector) noexcept {
    return x2(vector.components);
  }

  v_f32_3::ValueType x3(const v_f32_3 &vector) noexcept {
    return x3(vector.components);
  }

  template <>
  v_f32_3 replaceComponent<VectorIndices::X>(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::X>(vector.components, scalar);
  }

  template <>
  v_f32_3 replaceComponent<VectorIndices::Y>(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Y>(vector.components, scalar);
  }

  template <>
  v_f32_3 replaceComponent<VectorIndices::Z>(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceComponent<VectorIndices::Z>(vector.components, scalar);
  }

  v_f32_3 replaceX(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceX(vector.components, scalar);
  }

  v_f32_3 replaceY(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceY(vector.components, scalar);
  }

  v_f32_3 replaceZ(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceZ(vector.components, scalar);
  }

  v_f32_3 replaceX1(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceX1(vector.components, scalar);
  }

  v_f32_3 replaceX2(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceX2(vector.components, scalar);
  }

  v_f32_3 replaceX3(const v_f32_3 &vector, const v_f32_3::ValueType scalar) noexcept {
    return replaceX3(vector.components, scalar);
  }

  v_f32_3 replaceComponent(const v_f32_3 &vector, const v_f32_3 &replacement, const ASizeT index) noexcept {
    assert(index < v_f32_3::SIZE);
    return replaceComponent(vector.components, replacement.components, index);
  }

  v_f32_3 replaceComponent(const v_f32_3 &vector, const v_f32_3::ValueType replacement, const ASizeT index) noexcept {
    assert(index < v_f32_3::SIZE);
    return replaceComponent(vector.components, replacement, index);
  }
}
