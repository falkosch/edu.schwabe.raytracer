#include "vectorization/v_ui16_8/blends.h"

#include "vectorization/blends/blend_masked_128i.h"

namespace vectorization {
  v_ui16_8 blendMasked(const v_ui16_8 &a, const v_ui16_8 &b, const v_ui16_8 &mask) noexcept {
    return blendMasked16(a.components, b.components, mask.components);
  }
}
