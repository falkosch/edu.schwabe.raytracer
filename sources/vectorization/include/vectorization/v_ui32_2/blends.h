#pragma once

#include "type.h"

#include "vectorization/v_ui32_4/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY>
  // generic blend of two vectors
  v_ui32_2 blend(const v_ui32_2 &a, const v_ui32_2 &b) noexcept {
    return blend<SelectX, SelectY, false, false>(v_ui32_4(a.components), v_ui32_4(b.components)).components;
  }

  v_ui32_2 blendMasked(const v_ui32_2 &onBitNotSet, const v_ui32_2 &onBitSet, const v_ui32_2 &mask) noexcept;
}
