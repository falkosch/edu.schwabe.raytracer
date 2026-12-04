#include "vectorization/v_ui8_32/blends.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/blends/blend_masked_256i.h"
#endif

namespace vectorization {
  v_ui8_32 blendMasked(const v_ui8_32 &a, const v_ui8_32 &b, const v_ui8_32 &mask) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return blendMasked(a.components, b.components, mask.components);
#else
    return v_ui8_32(
        blendMasked(lowerHalf(a), lowerHalf(b), lowerHalf(mask)),
        blendMasked(upperHalf(a), upperHalf(b), upperHalf(mask))
    );
#endif
  }
}
