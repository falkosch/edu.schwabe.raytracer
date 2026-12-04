#include "vectorization/v_ui8_16/blends.h"

#include "vectorization/blends/blend_masked_128i.h"

namespace vectorization {
  v_ui8_16 blendMasked(const v_ui8_16 &a, const v_ui8_16 &b, const v_ui8_16 &mask) noexcept {
    return blendMasked(a.components, b.components, mask.components);
  }
}
