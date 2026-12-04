#pragma once

#include "type.h"

#include "vectorization/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY>
  // generic blend of two vectors
  v_f32_2 blend(const v_f32_2 &a, const v_f32_2 &b) noexcept {
    return blend<SelectX, SelectY, false, false>(a.components, b.components);
  }

  v_f32_2 blendMasked(const v_f32_2 &onBitNotSet, const v_f32_2 &onBitSet, const v_f32_2 &mask) noexcept;

  v_f32_2
  blendMasked(const v_f32_2 &onBitNotSet, const v_f32_2 &onBitSet, const v_f32_2::VectorBoolType &mask) noexcept;
}
