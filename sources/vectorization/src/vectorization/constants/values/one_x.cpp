#include "vectorization/constants/values/one_x.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  [[nodiscard]] PackedFloat2_128 OneX<PackedFloat2_128>() noexcept {
    return packedConstant<PackedFloat2_128, Float_64{1}, true, false>();
  }

  template <>
  [[nodiscard]] PackedFloat4_128 OneX<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{1}, true, false, false, false>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  [[nodiscard]] PackedFloat4_256 OneX<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{1}, true, false, false, false>();
  }

  template <>
  [[nodiscard]] PackedFloat8_256 OneX<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{1}, true, false, false, false>();
  }
#endif
}
