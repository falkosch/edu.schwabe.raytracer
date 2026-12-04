#pragma once

#include "type.h"

#include "vectorization/v_i32_4/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY, bool SelectZ>
  // generic blend of two vectors
  v_i32_3 blend(const v_i32_3 &a, const v_i32_3 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, false>(v_i32_4(a.components), v_i32_4(b.components)).components;
  }

  v_i32_3 x_yz(const v_i32_3 &a, const v_i32_3 &b) noexcept;

  v_i32_3 blendMasked(const v_i32_3 &onBitNotSet, const v_i32_3 &onBitSet, const v_i32_3 &mask) noexcept;
}
