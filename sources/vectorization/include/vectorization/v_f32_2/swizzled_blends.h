#pragma once

#include "type.h"
#include "vectorization/swizzled_blends.h"

namespace vectorization {
  // generic swizzled blend: swizzles both vectors alike, then takes each component from a (false) or from b (true)
  template <ASizeT X, ASizeT Y, bool SelectX, bool SelectY>
  v_f32_2 swizzledBlend(const v_f32_2 &a, const v_f32_2 &b) noexcept {
    static_assert(X < v_f32_2::SIZE, "Index is out of range");
    static_assert(Y < v_f32_2::SIZE, "Index is out of range");
    return swizzledBlend<X, Y, VectorIndices::Z, VectorIndices::W, SelectX, SelectY, false, false>(
        a.components, b.components
    );
  }

  // The named ones take the component before the underscore from a and the one after it from b.

  v_f32_2 x_x(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 x_y(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 y_x(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  v_f32_2 y_y(const v_f32_2 &a, const v_f32_2 &b) noexcept;

  template <ASizeT X, ASizeT Y>
  v_f32_2 swizzledBlendMasked(const v_f32_2 &a, const v_f32_2 &b, const v_f32_2 &mask) noexcept {
    static_assert(X < v_f32_2::SIZE, "Index is out of range");
    static_assert(Y < v_f32_2::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, VectorIndices::Z, VectorIndices::W>(a.components, b.components, mask.components);
  }

  template <ASizeT X, ASizeT Y>
  v_f32_2 swizzledBlendMasked(const v_f32_2 &a, const v_f32_2 &b, const v_f32_2::VectorBoolType &mask) noexcept {
    static_assert(X < v_f32_2::SIZE, "Index is out of range");
    static_assert(Y < v_f32_2::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, VectorIndices::Z, VectorIndices::W>(a.components, b.components, mask.components);
  }
}
