#include "vectorization/constants/masks/mask_x.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/constants/masks/mask_none.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskX<PackedFloat4_128>() noexcept {
    return _mm_castsi128_ps(_mm_srli_si128(MaskAll<PackedInts_128>(), VectorSizes::Z * sizeof(Float_32)));
  }

  template <>
  PackedFloat2_128 MaskX<PackedFloat2_128>() noexcept {
    return _mm_castsi128_pd(_mm_srli_si128(MaskAll<PackedInts_128>(), VectorSizes::X * sizeof(Float_64)));
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskX<PackedFloat8_256>() noexcept {
    return _mm256_blend_ps(MaskNone<PackedFloat8_256>(), MaskAll<PackedFloat8_256>(), 0b00010001);
  }

  template <>
  PackedFloat4_256 MaskX<PackedFloat4_256>() noexcept {
    return _mm256_blend_pd(MaskNone<PackedFloat4_256>(), MaskAll<PackedFloat4_256>(), 0b0001);
  }
#endif
}
