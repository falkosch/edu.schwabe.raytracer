#include "vectorization/constants/masks/mask_xy.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  PackedFloat4_128 MaskXY<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, ~UInt_32{0}, true, true, false, false>();
  }

  template <>
  PackedFloat2_128 MaskXY<PackedFloat2_128>() noexcept {
    return MaskAll<PackedFloat2_128>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat8_256 MaskXY<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, ~UInt_32{0}, true, true, false, false>();
  }

  template <>
  PackedFloat4_256 MaskXY<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, ~UInt_64{0}, true, true, false, false>();
  }
#endif
}
