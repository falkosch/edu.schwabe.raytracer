#pragma once

#include "type.h"

#include "blends.h"
#include "swizzles.h"

namespace vectorization {
  // Swizzles both vectors by the indices and blends them by the selectors
  template <
      ASizeT X1, ASizeT X2, ASizeT X3, ASizeT X4, ASizeT X5, ASizeT X6, ASizeT X7, ASizeT X8, bool SelectX1,
      bool SelectX2, bool SelectX3, bool SelectX4, bool SelectX5, bool SelectX6, bool SelectX7, bool SelectX8>
  v_ui16_8 swizzledBlend(const v_ui16_8 &a, const v_ui16_8 &b) noexcept {
    return blend<SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8>(
        swizzle<X1, X2, X3, X4, X5, X6, X7, X8>(a), swizzle<X1, X2, X3, X4, X5, X6, X7, X8>(b)
    );
  }

  template <ASizeT... Indices>
  v_ui16_8 swizzledBlendMasked(const v_ui16_8 &a, const v_ui16_8 &b, const v_ui16_8 &mask) noexcept {
    return blendMasked(swizzle<Indices...>(a), swizzle<Indices...>(b), mask);
  }
}
