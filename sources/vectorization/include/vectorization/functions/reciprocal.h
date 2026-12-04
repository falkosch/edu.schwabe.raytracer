#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 reciprocal(Float_32 value) noexcept;
  [[nodiscard]] Float_64 reciprocal(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 reciprocal(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 reciprocal(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 reciprocal(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 reciprocal(const PackedFloat4_256 &values) noexcept;
}
