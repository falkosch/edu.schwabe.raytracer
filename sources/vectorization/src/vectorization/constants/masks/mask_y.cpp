#include "vectorization/constants/masks/mask_y.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskY<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, false, true, false, false>();
  }

  template <>
  PackedFloat2_128 MaskY<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, ~UInt_64{0}, false, true>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskY<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, false, true, false, false>();
  }

  template <>
  PackedFloat4_256 MaskY<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, false, true, false, false>();
  }
#endif
}
