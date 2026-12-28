#include "vectorization/constants/values/one_z.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  [[nodiscard]] PackedFloat4_128 OneZ<PackedFloat4_128>() noexcept {
    return packedConstant<PackedFloat4_128, Float_32{1}, false, false, true, false>();
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  [[nodiscard]] PackedFloat4_256 OneZ<PackedFloat4_256>() noexcept {
    return packedConstant<PackedFloat4_256, Float_64{1}, false, false, true, false>();
  }

  template <>
  [[nodiscard]] PackedFloat8_256 OneZ<PackedFloat8_256>() noexcept {
    return packedConstant<PackedFloat8_256, Float_32{1}, false, false, true, false>();
  }
#endif
}
