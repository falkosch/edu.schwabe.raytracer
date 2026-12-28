#include "vectorization/constants/values/sin45.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define SIN_45 0.70710678118654752440084436210485

  template <>
  Float_32 Sin45<Float_32>() noexcept {
    return x(Sin45<PackedFloat4_128>());
  }

  template <>
  Float_64 Sin45<Float_64>() noexcept {
    return x(Sin45<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 Sin45<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{SIN_45}>();
  }

  template <>
  PackedFloat4_128 Sin45<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{SIN_45}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 Sin45<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{SIN_45}>();
  }

  template <>
  PackedFloat8_256 Sin45<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{SIN_45}>();
  }
#endif
}
