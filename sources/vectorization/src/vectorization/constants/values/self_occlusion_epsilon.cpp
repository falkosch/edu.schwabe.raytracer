#include "vectorization/constants/values/self_occlusion_epsilon.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
#define SELF_OCCLUSION_EPSILON 0.001953125

  template <>
  Float_32 SelfOcclusionEpsilon<Float_32>() noexcept {
    return x(SelfOcclusionEpsilon<PackedFloat4_128>());
  }

  template <>
  Float_64 SelfOcclusionEpsilon<Float_64>() noexcept {
    return x(SelfOcclusionEpsilon<PackedFloat2_128>());
  }

  template <>
  PackedFloat2_128 SelfOcclusionEpsilon<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{SELF_OCCLUSION_EPSILON}>();
  }

  template <>
  PackedFloat4_128 SelfOcclusionEpsilon<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{SELF_OCCLUSION_EPSILON}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 SelfOcclusionEpsilon<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{SELF_OCCLUSION_EPSILON}>();
  }

  template <>
  PackedFloat8_256 SelfOcclusionEpsilon<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{SELF_OCCLUSION_EPSILON}>();
  }
#endif
}
