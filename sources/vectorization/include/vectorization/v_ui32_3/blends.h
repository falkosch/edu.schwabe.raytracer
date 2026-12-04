#pragma once

#include "type.h"

#include "vectorization/v_ui32_4/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY, bool SelectZ>
  // generic blend of two vectors
  v_ui32_3 blend(const v_ui32_3 &a, const v_ui32_3 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, false>(v_ui32_4(a.components), v_ui32_4(b.components)).components;
  }

  v_ui32_3 x_yz(const v_ui32_3 &a, const v_ui32_3 &b) noexcept;

  v_ui32_3 blendMasked(const v_ui32_3 &onBitNotSet, const v_ui32_3 &onBitSet, const v_ui32_3 &mask) noexcept;
}
