#pragma once

#include "type.h"

#include "vectorization/blends.h"

namespace vectorization {
  template <bool SelectX, bool SelectY, bool SelectZ>
  // generic blend of two vectors
  v_f32_3 blend(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return blend<SelectX, SelectY, SelectZ, false>(a.components, b.components);
  }

  v_f32_3 x_yz(const v_f32_3 &a, const v_f32_3 &b) noexcept;

  v_f32_3 blendMasked(const v_f32_3 &onBitNotSet, const v_f32_3 &onBitSet, const v_f32_3 &mask) noexcept;

  v_f32_3
  blendMasked(const v_f32_3 &onBitNotSet, const v_f32_3 &onBitSet, const v_f32_3::VectorBoolType &mask) noexcept;
}
