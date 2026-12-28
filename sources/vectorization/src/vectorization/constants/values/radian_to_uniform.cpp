#include "vectorization/constants/values/radian_to_uniform.h"

#include "vectorization/constants/packed_constant.h"
#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define RADIAN_TO_UNIFORM (0.5 / C_PI)

  template <>
  Float_32 RadianToUniform<Float_32>() noexcept {
    return x(RadianToUniform<PackedFloat4_128>());
  }

  template <>
  Float_64 RadianToUniform<Float_64>() noexcept {
    return x(RadianToUniform<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 RadianToUniform<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{RADIAN_TO_UNIFORM}>();
  }

  template <>
  PackedFloat4_128 RadianToUniform<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{RADIAN_TO_UNIFORM}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 RadianToUniform<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{RADIAN_TO_UNIFORM}>();
  }

  template <>
  PackedFloat8_256 RadianToUniform<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{RADIAN_TO_UNIFORM}>();
  }
#endif
}
