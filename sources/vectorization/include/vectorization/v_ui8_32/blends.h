#pragma once

#include "type.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/blends/blend_256i.h"
#else
#include "accessors.h"
#include "vectorization/v_ui8_16/blends.h"
#endif

namespace vectorization {
  // Each lane comes from b where its selector is true, from a otherwise
  template <
      bool SelectX1, bool SelectX2, bool SelectX3, bool SelectX4, bool SelectX5, bool SelectX6, bool SelectX7,
      bool SelectX8, bool SelectX9, bool SelectX10, bool SelectX11, bool SelectX12, bool SelectX13, bool SelectX14,
      bool SelectX15, bool SelectX16, bool SelectX17, bool SelectX18, bool SelectX19, bool SelectX20, bool SelectX21,
      bool SelectX22, bool SelectX23, bool SelectX24, bool SelectX25, bool SelectX26, bool SelectX27, bool SelectX28,
      bool SelectX29, bool SelectX30, bool SelectX31, bool SelectX32>
  v_ui8_32 blend(const v_ui8_32 &a, const v_ui8_32 &b) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return blend8<
        SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8, SelectX9, SelectX10, SelectX11,
        SelectX12, SelectX13, SelectX14, SelectX15, SelectX16, SelectX17, SelectX18, SelectX19, SelectX20, SelectX21,
        SelectX22, SelectX23, SelectX24, SelectX25, SelectX26, SelectX27, SelectX28, SelectX29, SelectX30, SelectX31,
        SelectX32>(a.components, b.components);
#else
    return v_ui8_32(
        blend<
            SelectX1, SelectX2, SelectX3, SelectX4, SelectX5, SelectX6, SelectX7, SelectX8, SelectX9, SelectX10,
            SelectX11, SelectX12, SelectX13, SelectX14, SelectX15, SelectX16>(lowerHalf(a), lowerHalf(b)),
        blend<
            SelectX17, SelectX18, SelectX19, SelectX20, SelectX21, SelectX22, SelectX23, SelectX24, SelectX25,
            SelectX26, SelectX27, SelectX28, SelectX29, SelectX30, SelectX31, SelectX32>(upperHalf(a), upperHalf(b))
    );
#endif
  }

  v_ui8_32 blendMasked(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &mask) noexcept;
}
