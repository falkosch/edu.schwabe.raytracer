#pragma once

#include "accessors.h"
#include "type.h"

#include "vectorization/v_ui64_4/blends.h"

namespace vectorization {
  template <
      bool SelectX1, bool SelectX2, bool SelectX3, bool SelectX4, bool SelectX5, bool SelectX6, bool SelectX7,
      bool SelectX8>
  v_ui64_8 blend(const v_ui64_8 &a, const v_ui64_8 &b) noexcept {
    return v_ui64_8(
        blend<SelectX1, SelectX2, SelectX3, SelectX4>(lowerHalf(a), lowerHalf(b)),
        blend<SelectX5, SelectX6, SelectX7, SelectX8>(upperHalf(a), upperHalf(b))
    );
  }

  v_ui64_8 blendMasked(const v_ui64_8 &onBitNotSet, const v_ui64_8 &onBitSet, const v_ui64_8 &mask) noexcept;
}
