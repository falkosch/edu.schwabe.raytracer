#include "vectorization/constants/values/negative_one.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
  template <>
  Int_8 NegativeOne() noexcept {
    return Int_8{-1};
  }

  template <>
  Int_16 NegativeOne() noexcept {
    return Int_16{-1};
  }

  template <>
  Int_32 NegativeOne() noexcept {
    return Int_32{-1};
  }

  template <>
  Int_64 NegativeOne() noexcept {
    return Int_64{-1};
  }

  template <>
  PackedFloat2_128 NegativeOne<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{-1}>();
  }

  template <>
  PackedFloat4_128 NegativeOne<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{-1}>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 NegativeOne<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{-1}>();
  }

  template <>
  PackedFloat8_256 NegativeOne<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{-1}>();
  }
#endif

  template <>
  Float_32 NegativeOne<Float_32>() noexcept {
    return x(NegativeOne<PackedFloat4_128>());
  }

  template <>
  Float_64 NegativeOne<Float_64>() noexcept {
    return x(NegativeOne<PackedFloat2_128>());
  }
}
