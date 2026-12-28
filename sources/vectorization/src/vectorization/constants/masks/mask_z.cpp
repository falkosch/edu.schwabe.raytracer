#include "vectorization/constants/masks/mask_z.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskZ<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, false, false, true, false>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskZ<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, false, false, true, false>();
  }

  template <>
  PackedFloat4_256 MaskZ<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, false, false, true, false>();
  }
#endif
}
