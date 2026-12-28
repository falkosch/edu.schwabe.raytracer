#include "vectorization/constants/values/one_y.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  [[nodiscard]] PackedFloat4_128 OneY<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{1}, false, true, false, false>();
  }

  template <>
  [[nodiscard]] PackedFloat2_128 OneY<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{1}, false, true>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  [[nodiscard]] PackedFloat4_256 OneY<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{1}, false, true, false, false>();
  }

  template <>
  [[nodiscard]] PackedFloat8_256 OneY<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{1}, false, true, false, false>();
  }
#endif
}
