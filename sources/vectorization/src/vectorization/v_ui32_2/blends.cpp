#include "vectorization/v_ui32_2/blends.h"

namespace vectorization {
  v_ui32_2 blendMasked(const v_ui32_2 &onBitNotSet, const v_ui32_2 &onBitSet, const v_ui32_2 &mask) noexcept {
    return blendMasked(v_ui32_4(onBitNotSet.components), v_ui32_4(onBitSet.components), v_ui32_4(mask.components))
        .components;
  }
}
