#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] PackedFloat4_128 add(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept;
  [[nodiscard]] PackedFloat2_128 add(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  [[nodiscard]] PackedFloat8_256 add(const PackedFloat8_256 &a, const PackedFloat8_256 &b) noexcept;
  [[nodiscard]] PackedFloat4_256 add(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept;

  [[nodiscard]] PackedFloat4_128 addX(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept;
  [[nodiscard]] PackedFloat2_128 addX(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;
}
