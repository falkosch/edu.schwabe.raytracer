#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] PackedFloat4_128 multiply(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept;
  [[nodiscard]] PackedFloat2_128 multiply(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  [[nodiscard]] PackedFloat8_256 multiply(const PackedFloat8_256 &a, const PackedFloat8_256 &b) noexcept;
  [[nodiscard]] PackedFloat4_256 multiply(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept;

  [[nodiscard]] PackedFloat4_128 multiplyX(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept;
  [[nodiscard]] PackedFloat2_128 multiplyX(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  // Products of 8-bit lanes of either signedness, wrapping around on overflow
  [[nodiscard]] PackedInts_128 multiply8(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 multiply8(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;

  // Products of 64-bit lanes of either signedness, wrapping around on overflow
  [[nodiscard]] PackedInts_128 multiply64(const PackedInts_128 &a, const PackedInts_128 &b) noexcept;
  [[nodiscard]] PackedInts_256 multiply64(const PackedInts_256 &a, const PackedInts_256 &b) noexcept;
}
