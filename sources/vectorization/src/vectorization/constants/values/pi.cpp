#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
  const PackedFloat2_128 Pi_PackedFloat2_128 = _mm_set1_pd(Float_64{C_PI});
  const PackedFloat4_128 Pi_PackedFloat4_128 = _mm_set1_ps(Float_32{C_PI});
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  const PackedFloat4_256 Pi_PackedFloat4_256 = _mm256_set1_pd(Float_64{C_PI});
  const PackedFloat8_256 Pi_PackedFloat8_256 = _mm256_set1_ps(Float_32{C_PI});
#endif

  template <>
  Float_32 Pi<Float_32>() noexcept {
    return x(Pi_PackedFloat4_128);
  }

  template <>
  Float_64 Pi<Float_64>() noexcept {
    return x(Pi_PackedFloat2_128);
  }

  template <>
  PackedFloat2_128 Pi<PackedFloat2_128>() noexcept {
    return Pi_PackedFloat2_128;
  }

  template <>
  PackedFloat4_128 Pi<PackedFloat4_128>() noexcept {
    return Pi_PackedFloat4_128;
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 Pi<PackedFloat4_256>() noexcept {
    return Pi_PackedFloat4_256;
  }

  template <>
  PackedFloat8_256 Pi<PackedFloat8_256>() noexcept {
    return Pi_PackedFloat8_256;
  }
#endif
}
