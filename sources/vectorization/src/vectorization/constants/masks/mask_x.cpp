#include "vectorization/constants/masks/mask_x.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskX<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, true, false, false, false>();
  }

  template <>
  PackedFloat2_128 MaskX<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, ~UInt_64{0}, true, false>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskX<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, true, false, false, false>();
  }

  template <>
  PackedFloat4_256 MaskX<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, true, false, false, false>();
  }
#endif
}
