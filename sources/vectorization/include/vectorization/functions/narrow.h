#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Keeps the lower half of each lane's bits, the lanes of lower first: wraps around like the scalar conversions.

  // Eight 32-bit lanes to 16 bits
  [[nodiscard]] PackedInts_128 narrowTo16(const PackedInts_128 &lower, const PackedInts_128 &upper) noexcept;

  // Sixteen 16-bit lanes to 8 bits
  [[nodiscard]] PackedInts_128 narrowTo8(const PackedInts_128 &lower, const PackedInts_128 &upper) noexcept;
}
