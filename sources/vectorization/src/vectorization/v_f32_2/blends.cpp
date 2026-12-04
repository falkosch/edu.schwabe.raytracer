#include "vectorization/v_f32_2/blends.h"

namespace vectorization {
  v_f32_2 blendMasked(const v_f32_2 &onBitNotSet, const v_f32_2 &onBitSet, const v_f32_2 &mask) noexcept {
    return blendMasked(onBitNotSet.components, onBitSet.components, mask.components);
  }

  v_f32_2
  blendMasked(const v_f32_2 &onBitNotSet, const v_f32_2 &onBitSet, const v_f32_2::VectorBoolType &mask) noexcept {
    return blendMasked(onBitNotSet.components, onBitSet.components, mask.components);
  }
}
