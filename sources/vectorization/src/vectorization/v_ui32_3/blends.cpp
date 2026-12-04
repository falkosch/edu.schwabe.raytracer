#include "vectorization/v_ui32_3/blends.h"

namespace vectorization {
  v_ui32_3 x_yz(const v_ui32_3 &a, const v_ui32_3 &b) noexcept {
    return blend<false, true, true>(a, b);
  }

  v_ui32_3 blendMasked(const v_ui32_3 &onBitNotSet, const v_ui32_3 &onBitSet, const v_ui32_3 &mask) noexcept {
    return blendMasked(v_ui32_4(onBitNotSet.components), v_ui32_4(onBitSet.components), v_ui32_4(mask.components))
        .components;
  }
}
