#pragma once

#include "blends.h"
#include "swizzles.h"

namespace vectorization {
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W,
            bool SelectX, bool SelectY, bool SelectZ, bool SelectW>
  // swizzles both vectors alike, then takes each component from a (false) or from b (true), like the 32-bit ones
  v_ui64_4 swizzledBlend(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, SelectW>(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b));
  }

  // (a[X], a[Y], b[Z], b[W]), like v_i32_4's
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_ui64_4 swizzledBlend2x2(const v_ui64_4 &a, const v_ui64_4 &b) noexcept {
    return blend<false, false, true, true>(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b));
  }

  v_ui64_4 xy_xy(const v_ui64_4 &a, const v_ui64_4 &b) noexcept;
  v_ui64_4 zw_zw(const v_ui64_4 &a, const v_ui64_4 &b) noexcept;

  // Swizzles both vectors alike, then takes the lanes from b where the mask's highest bit is set, else from a
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_ui64_4 swizzledBlendMasked(const v_ui64_4 &a, const v_ui64_4 &b, const v_ui64_4 &mask) noexcept {
    return blendMasked(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b), mask);
  }
}
