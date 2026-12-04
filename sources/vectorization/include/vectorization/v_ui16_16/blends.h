#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/blends/blend_256i.h"
#else
#include "accessors.h"
#include "vectorization/v_ui16_8/blends.h"
#endif

namespace vectorization {
  // Each lane comes from b where its selector is true, from a otherwise
  template <
      bool SelectX1, bool SelectX2, bool SelectX3, bool SelectX4, bool SelectX5, bool SelectX6, bool SelectX7,
      bool SelectX8, bool SelectX9, bool SelectX10, bool SelectX11, bool SelectX12, bool SelectX13, bool SelectX14,
      bool SelectX15, bool SelectX16>
  v_ui16_16 blend(const v_ui16_16 &a, const v_ui16_16 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return blend16<
        SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8, SelectX9, SelectX10, SelectX11,
        SelectX12, SelectX13, SelectX14, SelectX15, SelectX16>(a.components, b.components);
#else
    return v_ui16_16(
        blend<SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8>(
            lowerHalf(a), lowerHalf(b)
        ),
        blend<SelectX9, SelectX10, SelectX11, SelectX12, SelectX13, SelectX14, SelectX15, SelectX16>(
            upperHalf(a), upperHalf(b)
        )
    );
#endif
  }

  v_ui16_16 blendMasked(const v_ui16_16 &a, const v_ui16_16 &b, const v_ui16_16 &mask) noexcept;
}
