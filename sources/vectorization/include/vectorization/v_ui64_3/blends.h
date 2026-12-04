#pragma once

#include "type.h"

#include "vectorization/v_ui64_4/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY, bool SelectZ>
  // generic blend of two vectors
  v_ui64_3 blend(const v_ui64_3 &a, const v_ui64_3 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, false>(v_ui64_4(a.components), v_ui64_4(b.components)).components;
  }

  v_ui64_3 x_yz(const v_ui64_3 &a, const v_ui64_3 &b) noexcept;

  v_ui64_3 blendMasked(const v_ui64_3 &onBitNotSet, const v_ui64_3 &onBitSet, const v_ui64_3 &mask) noexcept;
}
