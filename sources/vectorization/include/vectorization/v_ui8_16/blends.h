#pragma once

#include "type.h"

#include "vectorization/blends/blend_128i.h"

namespace vectorization {
  // Lane i comes from b where selector i is true, from a otherwise
  template <bool... Selects>
  v_ui8_16 blend(const v_ui8_16 &a, const v_ui8_16 &b) noexcept {
    return blend8<Selects...>(a.components, b.components);
  }

  v_ui8_16 blendMasked(const v_ui8_16 &a, const v_ui8_16 &b, const v_ui8_16 &mask) noexcept;
}
