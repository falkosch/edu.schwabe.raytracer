#include "vectorization/selects/selects_256s.h"

#include "vectorization/blends/blend_masked_256s.h"
#include "vectorization/constants/values/zero.h"
#include "vectorization/functions/compare.h"

namespace vectorization {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 select(const bool mask, const PackedFloat8_256 &onTrue, const PackedFloat8_256 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }

  PackedFloat8_256
  select(const PackedInts_256 &mask, const PackedFloat8_256 &onTrue, const PackedFloat8_256 &onFalse) noexcept {
    // reverse onTrue & onFalse since we test for mask components to be zero
    return blendMasked(onTrue, onFalse, compareEqual32(mask, Zero<PackedInts_256>()));
  }

  PackedFloat8_256
  select(const PackedFloat8_256 &mask, const PackedFloat8_256 &onTrue, const PackedFloat8_256 &onFalse) noexcept {
    // reverse onTrue & onFalse since we test for mask components to be zero
    return blendMasked(onTrue, onFalse, _mm256_cmp_ps(mask, Zero<PackedFloat8_256>(), _CMP_EQ_OQ));
  }
#endif
}
