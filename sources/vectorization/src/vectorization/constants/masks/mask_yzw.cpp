#include "vectorization/constants/masks/mask_yzw.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskYZW<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, false, true, true, true>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskYZW<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, false, true, true, true>();
  }

  template <>
  PackedFloat4_256 MaskYZW<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, false, true, true, true>();
  }
#endif
}
