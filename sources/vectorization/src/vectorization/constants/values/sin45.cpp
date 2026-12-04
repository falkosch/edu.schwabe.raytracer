#include "vectorization/constants/values/sin45.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define SIN_45 0.70710678118654752440084436210485

  const PackedFloat2_128 Sin45_PackedFloat2_128 = _mm_set1_pd(Float_64{SIN_45});
  const PackedFloat4_128 Sin45_PackedFloat4_128 = _mm_set1_ps(Float_32{SIN_45});
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  const PackedFloat4_256 Sin45_PackedFloat4_256 = _mm256_set1_pd(Float_64{SIN_45});
  const PackedFloat8_256 Sin45_PackedFloat8_256 = _mm256_set1_ps(Float_32{SIN_45});
#endif

  template <>
  Float_32 Sin45<Float_32>() noexcept {
    return x(Sin45_PackedFloat4_128);
  }

  template <>
  Float_64 Sin45<Float_64>() noexcept {
    return x(Sin45_PackedFloat2_128);
  }

  template <>
  PackedFloat2_128 Sin45<PackedFloat2_128>() noexcept {
    return Sin45_PackedFloat2_128;
  }

  template <>
  PackedFloat4_128 Sin45<PackedFloat4_128>() noexcept {
    return Sin45_PackedFloat4_128;
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 Sin45<PackedFloat4_256>() noexcept {
    return Sin45_PackedFloat4_256;
  }

  template <>
  PackedFloat8_256 Sin45<PackedFloat8_256>() noexcept {
    return Sin45_PackedFloat8_256;
  }
#endif
}
