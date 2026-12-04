#pragma once

#include "accessors.h"
#include "type.h"

#include "vectorization/v_f64_4/swizzles.h"

namespace vectorization {
  // Swizzles both halves by the same indices within the half, like v_f32_8.
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_f64_8 swizzle(const v_f64_8 &v) noexcept {
    return v_f64_8(swizzle<X, Y, Z, W>(lowerHalf(v)), swizzle<X, Y, Z, W>(upperHalf(v)));
  }

  v_f64_8 xxxx(const v_f64_8 &v) noexcept;
  v_f64_8 yyyy(const v_f64_8 &v) noexcept;
  v_f64_8 zzzz(const v_f64_8 &v) noexcept;
  v_f64_8 wwww(const v_f64_8 &v) noexcept;
  v_f64_8 xxyy(const v_f64_8 &v) noexcept;
  v_f64_8 xyxy(const v_f64_8 &v) noexcept;
  v_f64_8 yyww(const v_f64_8 &v) noexcept;
  v_f64_8 zzww(const v_f64_8 &v) noexcept;
  v_f64_8 zwzw(const v_f64_8 &v) noexcept;
}
