#include "vectorization/constants/values/radian_to_degree.h"

#include "vectorization/constants/packed_constant.h"
#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define RADIAN_TO_DEGREE (180.0 / C_PI)

  template <>
  Float_32 RadianToDegree<Float_32>() noexcept {
    return x(RadianToDegree<PackedFloat4_128>());
  }

  template <>
  Float_64 RadianToDegree<Float_64>() noexcept {
    return x(RadianToDegree<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 RadianToDegree<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{RADIAN_TO_DEGREE}>();
  }

  template <>
  PackedFloat4_128 RadianToDegree<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{RADIAN_TO_DEGREE}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 RadianToDegree<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{RADIAN_TO_DEGREE}>();
  }

  template <>
  PackedFloat8_256 RadianToDegree<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{RADIAN_TO_DEGREE}>();
  }
#endif
}
