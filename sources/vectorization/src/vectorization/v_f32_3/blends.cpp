#include "vectorization/v_f32_3/blends.h"

namespace vectorization {
  v_f32_3 x_yz(const v_f32_3 &a, const v_f32_3 &b) noexcept {
    return x_yzw(a.components, b.components);
  }

  v_f32_3 blendMasked(const v_f32_3 &onBitNotSet, const v_f32_3 &onBitSet, const v_f32_3 &mask) noexcept {
    return blendMasked(onBitNotSet.components, onBitSet.components, mask.components);
  }

  v_f32_3
  blendMasked(const v_f32_3 &onBitNotSet, const v_f32_3 &onBitSet, const v_f32_3::VectorBoolType &mask) noexcept {
    return blendMasked(onBitNotSet.components, onBitSet.components, mask.components);
  }
}
