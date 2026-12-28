#include "vectorization/constants/masks/mask_w.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskW<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, false, false, false, true>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskW<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, false, false, false, true>();
  }

  template <>
  PackedFloat4_256 MaskW<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, false, false, false, true>();
  }
#endif
}
