#pragma once

#include "type.h"

#include "blends.h"
#include "swizzles.h"

namespace vectorization {
  // Swizzles both vectors by the indices and blends them by the selectors
  template <
      ASizeT X1, ASizeT X2, ASizeT X3, ASizeT X4, ASizeT X5, ASizeT X6, ASizeT X7, ASizeT X8, ASizeT X9, ASizeT X10,
      ASizeT X11, ASizeT X12, ASizeT X13, ASizeT X14, ASizeT X15, ASizeT X16, bool SelectX1, bool SelectX2,
      bool SelectX3, bool SelectX4, bool SelectX5, bool SelectX6, bool SelectX7, bool SelectX8, bool SelectX9,
      bool SelectX10, bool SelectX11, bool SelectX12, bool SelectX13, bool SelectX14, bool SelectX15, bool SelectX16>
  v_ui8_16 swizzledBlend(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return blend<
        SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8, SelectX9, SelectX10, SelectX11,
        SelectX12, SelectX13, SelectX14, SelectX15, SelectX16>(
        swizzle<X1, X2, X3, X4, X5, X6, X7, X8, X9, X10, X11, X12, X13, X14, X15, X16>(a),
        swizzle<X1, X2, X3, X4, X5, X6, X7, X8, X9, X10, X11, X12, X13, X14, X15, X16>(b)
    );
  }

  template <ASizeT... Indices>
  v_ui8_16 swizzledBlendMasked(const v_ui8_16 &a, const v_ui8_16 &b, const v_ui8_16 &mask) noexcept {
    return blendMasked(swizzle<Indices...>(a), swizzle<Indices...>(b), mask);
  }
}
