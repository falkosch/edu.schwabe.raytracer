#pragma once

#include "type.h"

#include "vectorization/v_ui64_4/blends.h"
#include "vectorization/v_ui64_4/swizzled_blends.h"
#include "vectorization/v_ui64_4/swizzles.h"

namespace vectorization {
  // generic swizzled blend: swizzles both vectors alike, then takes each component from a (false) or from b (true)
  template <ASizeT X, ASizeT Y, ASizeT Z, bool SelectX, bool SelectY, bool SelectZ>
  v_ui64_3 swizzledBlend(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    static_assert(X < v_ui64_3::SIZE, "Index is out of range");
    static_assert(Y < v_ui64_3::SIZE, "Index is out of range");
    static_assert(Z < v_ui64_3::SIZE, "Index is out of range");
    return swizzledBlend<X, Y, Z, VectorIndices::W, SelectX, SelectY, SelectZ, false>(
               v_ui64_4(a.components), v_ui64_4(b.components)
    )
        .components;
  }

  // The named ones take the components before the underscore from a and the ones after it from b.
  v_ui64_3 xx_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;
  v_ui64_3 xy_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;
  v_ui64_3 xy_y(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;
  v_ui64_3 yz_x(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;
  v_ui64_3 x_xy(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;
  v_ui64_3 z_xy(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  // swizzles both vectors alike, then takes the lanes from b where the mask's highest bit is set, else from a
  template <ASizeT X, ASizeT Y, ASizeT Z>
  v_ui64_3 swizzledBlendMasked(const v_ui64_3 &a, const v_ui64_3 &b, const v_ui64_3 &mask) noexcept {
    static_assert(X < v_ui64_3::SIZE, "Index is out of range");
    static_assert(Y < v_ui64_3::SIZE, "Index is out of range");
    static_assert(Z < v_ui64_3::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, Z, VectorIndices::W>(
               v_ui64_4(a.components), v_ui64_4(b.components), v_ui64_4(mask.components)
    )
        .components;
  }
}
