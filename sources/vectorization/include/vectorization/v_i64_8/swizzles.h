#pragma once

#include "accessors.h"
#include "type.h"

#include "vectorization/v_i64_4/swizzles.h"

namespace vectorization {
  // Swizzles both halves by the same indices within the half, like v_i32_8.
  template <ASizeT X, ASizeT Y, ASizeT Z, ASizeT W>
  v_i64_8 swizzle(const v_i64_8 &v) noexcept {
    return v_i64_8(swizzle<X, Y, Z, W>(lowerHalf(v)), swizzle<X, Y, Z, W>(upperHalf(v)));
  }

  v_i64_8 xxxx(const v_i64_8 &v) noexcept;
  v_i64_8 yyyy(const v_i64_8 &v) noexcept;
  v_i64_8 zzzz(const v_i64_8 &v) noexcept;
  v_i64_8 wwww(const v_i64_8 &v) noexcept;
  v_i64_8 xxyy(const v_i64_8 &v) noexcept;
  v_i64_8 xyxy(const v_i64_8 &v) noexcept;
  v_i64_8 yyww(const v_i64_8 &v) noexcept;
  v_i64_8 zzww(const v_i64_8 &v) noexcept;
  v_i64_8 zwzw(const v_i64_8 &v) noexcept;
}
