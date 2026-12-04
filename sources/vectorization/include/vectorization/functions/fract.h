#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 fract(Float_32 value) noexcept;
  [[nodiscard]] Float_64 fract(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 fract(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 fract(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 fract(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 fract(const PackedFloat4_256 &values) noexcept;
}
