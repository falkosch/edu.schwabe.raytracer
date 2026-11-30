#pragma once

#include "type.h"
#include "vectorization/swizzled_blends.h"

namespace vectorization {
  // generic swizzled blend: swizzles both vectors alike, then takes each component from a (false) or from b (true)
  template <ASizeT X, ASizeT Y, ASizeT Z, bool SelectX, bool SelectY, bool SelectZ>
  v_f32_3 swizzledBlend(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    static_assert(X < v_f32_3::SIZE, "Index is out of range");
    static_assert(Y < v_f32_3::SIZE, "Index is out of range");
    static_assert(Z < v_f32_3::SIZE, "Index is out of range");
    return swizzledBlend<X, Y, Z, VectorIndices::W, SelectX, SelectY, SelectZ, false>(a.components, b.components);
  }

  // The named ones take the components before the underscore from a and the ones after it from b.

  v_f32_3 xx_x(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 xy_x(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 xy_y(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 yz_x(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 x_xy(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 z_xy(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  template <ASizeT X, ASizeT Y, ASizeT Z>
  v_f32_3 swizzledBlendMasked(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3 &mask) noexcept {
    static_assert(X < v_f32_3::SIZE, "Index is out of range");
    static_assert(Y < v_f32_3::SIZE, "Index is out of range");
    static_assert(Z < v_f32_3::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, Z, VectorIndices::W>(a.components, b.components, mask.components);
  }

  template <ASizeT X, ASizeT Y, ASizeT Z>
  v_f32_3 swizzledBlendMasked(const v_f32_3 &a, const v_f32_3 &b, const v_f32_3::VectorBoolType &mask) noexcept {
    static_assert(X < v_f32_3::SIZE, "Index is out of range");
    static_assert(Y < v_f32_3::SIZE, "Index is out of range");
    static_assert(Z < v_f32_3::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, Z, VectorIndices::W>(a.components, b.components, mask.components);
  }
}
