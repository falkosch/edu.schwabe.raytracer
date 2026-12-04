#pragma once

#include "type.h"

#include "vectorization/blends/blend_128i.h"

namespace vectorization {
  // Lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  v_ui16_8 blend(const v_ui16_8 &a, const v_ui16_8 &b) noexcept {
    return blend16<Selects...>(a.components, b.components);
  }

  v_ui16_8 blendMasked(const v_ui16_8 &a, const v_ui16_8 &b, const v_ui16_8 &mask) noexcept;
}
