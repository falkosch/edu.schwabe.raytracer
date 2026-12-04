#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 negate(Float_32 value) noexcept;
  [[nodiscard]] Float_64 negate(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 negate(const PackedFloat4_128 &v) noexcept;
  [[nodiscard]] PackedFloat2_128 negate(const PackedFloat2_128 &v) noexcept;

  [[nodiscard]] PackedFloat8_256 negate(const PackedFloat8_256 &v) noexcept;
  [[nodiscard]] PackedFloat4_256 negate(const PackedFloat4_256 &v) noexcept;
}
