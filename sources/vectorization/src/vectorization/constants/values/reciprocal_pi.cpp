#include "vectorization/constants/values/reciprocal_pi.h"

#include "vectorization/constants/packed_constant.h"
#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define RECIPROCAL_PI (1.0 / C_PI)

  template <>
  Float_32 ReciprocalPi<Float_32>() noexcept {
    return x(ReciprocalPi<PackedFloat4_128>());
  }

  template <>
  Float_64 ReciprocalPi<Float_64>() noexcept {
    return x(ReciprocalPi<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 ReciprocalPi<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{RECIPROCAL_PI}>();
  }

  template <>
  PackedFloat4_128 ReciprocalPi<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{RECIPROCAL_PI}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 ReciprocalPi<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{RECIPROCAL_PI}>();
  }

  template <>
  PackedFloat8_256 ReciprocalPi<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{RECIPROCAL_PI}>();
  }
#endif
}
