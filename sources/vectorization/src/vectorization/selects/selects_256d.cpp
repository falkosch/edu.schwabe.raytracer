#include "vectorization/selects/selects_256d.h"

#include "vectorization/blends/blend_masked_256d.h"
#include "vectorization/constants/values/zero.h"
#include "vectorization/functions/compare.h"

namespace vectorization {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat4_256 select(const bool mask, const PackedFloat4_256 &onTrue, const PackedFloat4_256 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }

  PackedFloat4_256
  select(const PackedInts_256 &mask, const PackedFloat4_256 &onTrue, const PackedFloat4_256 &onFalse) noexcept {
    // reverse onTrue & onFalse since we test for mask components to be zero
    return blendMasked(onTrue, onFalse, compareEqual64(mask, Zero<PackedInts_256>()));
  }

  PackedFloat4_256
  select(const PackedFloat4_256 &mask, const PackedFloat4_256 &onTrue, const PackedFloat4_256 &onFalse) noexcept {
    // reverse onTrue & onFalse since we test for mask components to be zero
    return blendMasked(onTrue, onFalse, _mm256_cmp_pd(mask, Zero<PackedFloat4_256>(), _CMP_EQ_OQ));
  }
#endif
}
