#pragma once

#include "blends.h"
#include "swizzles.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/swizzled_blends/swizzled_blend_2x2_256d.h"
#endif

namespace vectorization {
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W,
            bool SelectX, bool SelectY, bool SelectZ, bool SelectW>
  // swizzles both vectors alike, then takes each component from a (false) or from b (true), like the 32-bit ones
  v_f64_4 swizzledBlend(const v_f64_4 &a, const v_f64_4 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, SelectW>(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b));
  }

  // (a[X], a[Y], b[Z], b[W]), like v_f32_4's
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_f64_4 swizzledBlend2x2(const v_f64_4 &a, const v_f64_4 &b) noexcept {
    static_assert(X < v_f64_4::SIZE, "Index is out of range");
    static_assert(Y < v_f64_4::SIZE, "Index is out of range");
    static_assert(Z < v_f64_4::SIZE, "Index is out of range");
    static_assert(W < v_f64_4::SIZE, "Index is out of range");
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return swizzledBlend2x2<X, Y, Z, W>(a.components, b.components);
#else
    return blend<false, false, true, true>(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b));
#endif
  }

  v_f64_4 xx_xx(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 xx_yy(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 xy_xy(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 xy_zw(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 xz_xz(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 yx_xy(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 yy_yy(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 yw_yw(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 zz_yy(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 zz_zz(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 zw_zw(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  v_f64_4 ww_ww(const v_f64_4 &a, const v_f64_4 &b) noexcept;

  // Swizzles both vectors alike, then takes the lanes from b where the mask's highest bit is set, else from a
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_f64_4 swizzledBlendMasked(const v_f64_4 &a, const v_f64_4 &b, const v_f64_4 &mask) noexcept {
    return blendMasked(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b), mask);
  }

  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_f64_4 swizzledBlendMasked(const v_f64_4 &a, const v_f64_4 &b, const v_f64_4::VectorBoolType &mask) noexcept {
    return blendMasked(swizzle<X, Y, Z, W>(a), swizzle<X, Y, Z, W>(b), mask);
  }
}
