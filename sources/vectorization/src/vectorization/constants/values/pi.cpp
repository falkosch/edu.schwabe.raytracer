#include "vectorization/constants/values/pi.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
  template <>
  Float_32 Pi<Float_32>() noexcept {
    return x(Pi<PackedFloat4_128>());
  }

  template <>
  Float_64 Pi<Float_64>() noexcept {
    return x(Pi<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 Pi<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{C_PI}>();
  }

  template <>
  PackedFloat4_128 Pi<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{C_PI}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 Pi<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{C_PI}>();
  }

  template <>
  PackedFloat8_256 Pi<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{C_PI}>();
  }
#endif
}
