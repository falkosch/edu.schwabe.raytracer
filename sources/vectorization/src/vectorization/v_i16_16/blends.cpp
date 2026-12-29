#include "vectorization/v_i16_16/blends.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/blends/blend_masked_256i.h"
#endif

namespace vectorization {
  v_i16_16 blendMasked(const v_i16_16 &a, const v_i16_16 &b, const v_i16_16 &mask) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return blendMasked16(a.components, b.components, mask.components);
#else
    return v_i16_16(
        blendMasked(lowerHalf(a), lowerHalf(b), lowerHalf(mask)),
        blendMasked(upperHalf(a), upperHalf(b), upperHalf(mask))
    );
#endif
  }
}
