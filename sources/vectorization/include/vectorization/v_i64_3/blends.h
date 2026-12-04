#pragma once

#include "type.h"

#include "vectorization/v_i64_4/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY, bool SelectZ>
  // generic blend of two vectors
  v_i64_3 blend(const v_i64_3 &a, const v_i64_3 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, false>(v_i64_4(a.components), v_i64_4(b.components)).components;
  }

  v_i64_3 x_yz(const v_i64_3 &a, const v_i64_3 &b) noexcept;

  v_i64_3 blendMasked(const v_i64_3 &onBitNotSet, const v_i64_3 &onBitSet, const v_i64_3 &mask) noexcept;
}
