#include "vectorization/constants/values/reciprocal_pi.h"

#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define RECIPROCAL_PI (1.0 / C_PI)

  const PackedFloat2_128 ReciprocalPi_PackedFloat2_128 = _mm_set1_pd(Float_64{RECIPROCAL_PI});
  const PackedFloat4_128 ReciprocalPi_PackedFloat4_128 = _mm_set1_ps(Float_32{RECIPROCAL_PI});
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  const PackedFloat4_256 ReciprocalPi_PackedFloat4_256 = _mm256_set1_pd(Float_64{RECIPROCAL_PI});
  const PackedFloat8_256 ReciprocalPi_PackedFloat8_256 = _mm256_set1_ps(Float_32{RECIPROCAL_PI});
#endif

  template <>
  Float_32 ReciprocalPi<Float_32>() noexcept {
    return x(ReciprocalPi_PackedFloat4_128);
  }

  template <>
  Float_64 ReciprocalPi<Float_64>() noexcept {
    return x(ReciprocalPi_PackedFloat2_128);
  }

  template <>
  PackedFloat2_128 ReciprocalPi<PackedFloat2_128>() noexcept {
    return ReciprocalPi_PackedFloat2_128;
  }

  template <>
  PackedFloat4_128 ReciprocalPi<PackedFloat4_128>() noexcept {
    return ReciprocalPi_PackedFloat4_128;
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 ReciprocalPi<PackedFloat4_256>() noexcept {
    return ReciprocalPi_PackedFloat4_256;
  }

  template <>
  PackedFloat8_256 ReciprocalPi<PackedFloat8_256>() noexcept {
    return ReciprocalPi_PackedFloat8_256;
  }
#endif
}
