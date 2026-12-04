#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] PackedFloat4_128 blendMasked(
      const PackedFloat4_128 &onBitNotSet, const PackedFloat4_128 &onBitSet, const PackedFloat4_128 &mask
  ) noexcept;

  [[nodiscard]] PackedFloat4_128 blendMasked(
      const PackedFloat4_128 &onBitNotSet, const PackedFloat4_128 &onBitSet, const PackedInts_128 &mask
  ) noexcept;
}
