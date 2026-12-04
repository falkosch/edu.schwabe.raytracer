#include "vectorization/v_i32_2/blends.h"

namespace vectorization {
  v_i32_2 blendMasked(const v_i32_2 &onBitNotSet, const v_i32_2 &onBitSet, const v_i32_2 &mask) noexcept {
    return blendMasked(v_i32_4(onBitNotSet.components), v_i32_4(onBitSet.components), v_i32_4(mask.components))
        .components;
  }
}
