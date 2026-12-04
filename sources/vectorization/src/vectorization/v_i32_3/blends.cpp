#include "vectorization/v_i32_3/blends.h"

namespace vectorization {
  v_i32_3 x_yz(const v_i32_3 &a, const v_i32_3 &b) noexcept {
    return blend<false, true, true>(a, b);
  }

  v_i32_3 blendMasked(const v_i32_3 &onBitNotSet, const v_i32_3 &onBitSet, const v_i32_3 &mask) noexcept {
    return blendMasked(v_i32_4(onBitNotSet.components), v_i32_4(onBitSet.components), v_i32_4(mask.components))
        .components;
  }
}
