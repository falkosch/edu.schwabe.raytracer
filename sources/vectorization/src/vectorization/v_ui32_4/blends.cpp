#include "vectorization/v_ui32_4.h"

#include "vectorization/blends/blend_masked_128i.h"

namespace vectorization {
  template <>
  v_ui32_4 blend<false, false, false, false>(const v_ui32_4 &a, const v_ui32_4 &) noexcept {
    return a;
  }

  template <>
  v_ui32_4 blend<true, true, true, true>(const v_ui32_4 &, const v_ui32_4 &b) noexcept {
    return b;
  }

  v_ui32_4 blendMasked(const v_ui32_4 &a, const v_ui32_4 &b, const v_ui32_4 &mask) noexcept {
    return blendMasked32(a.components, b.components, mask.components);
  }
}
