#pragma once

#include "type.h"

#include "vectorization/v_ui32_4/blends.h"
#include "vectorization/v_ui32_4/swizzled_blends.h"
#include "vectorization/v_ui32_4/swizzles.h"

namespace vectorization {
  // generic swizzled blend: swizzles both vectors alike, then takes each component from a (false) or from b (true)
  template <ASizeT X, ASizeT Y, bool SelectX, bool SelectY>
  v_ui32_2 swizzledBlend(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    static_assert(X < v_ui32_2::SIZE, "Index is out of range");
    static_assert(Y < v_ui32_2::SIZE, "Index is out of range");
    return swizzledBlend<X, Y, VectorIndices::Z, VectorIndices::W, SelectX, SelectY, false, false>(
               v_ui32_4(a.components), v_ui32_4(b.components)
    )
        .components;
  }

  // The named ones take the component before the underscore from a and the one after it from b.
  v_ui32_2 x_x(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;
  v_ui32_2 x_y(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;
  v_ui32_2 y_x(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;
  v_ui32_2 y_y(const v_ui32_2 &a, const v_ui32_2 &b) noexcept;

  // swizzles both vectors alike, then takes the lanes from b where the mask's highest bit is set, else from a
  template <ASizeT X, ASizeT Y>
  v_ui32_2 swizzledBlendMasked(const v_ui32_2 &a, const v_ui32_2 &b, const v_ui32_2 &mask) noexcept {
    static_assert(X < v_ui32_2::SIZE, "Index is out of range");
    static_assert(Y < v_ui32_2::SIZE, "Index is out of range");
    return swizzledBlendMasked<X, Y, VectorIndices::Z, VectorIndices::W>(
               v_ui32_4(a.components), v_ui32_4(b.components), v_ui32_4(mask.components)
    )
        .components;
  }
}
