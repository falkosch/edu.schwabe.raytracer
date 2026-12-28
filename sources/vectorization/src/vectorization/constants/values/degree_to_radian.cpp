#include "vectorization/constants/values/degree_to_radian.h"

#include "vectorization/constants/packed_constant.h"
#include "vectorization/constants/values/pi.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define DEGREE_TO_RADIAN (C_PI / 180.0)

  template <>
  Float_32 DegreeToRadian<Float_32>() noexcept {
    return x(DegreeToRadian<PackedFloat4_128>());
  }

  template <>
  Float_64 DegreeToRadian<Float_64>() noexcept {
    return x(DegreeToRadian<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 DegreeToRadian<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{DEGREE_TO_RADIAN}>();
  }

  template <>
  PackedFloat4_128 DegreeToRadian<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{DEGREE_TO_RADIAN}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 DegreeToRadian<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{DEGREE_TO_RADIAN}>();
  }

  template <>
  PackedFloat8_256 DegreeToRadian<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{DEGREE_TO_RADIAN}>();
  }
#endif
}
