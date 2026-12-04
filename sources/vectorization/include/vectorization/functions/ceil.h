#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 ceil(Float_32 value) noexcept;
  [[nodiscard]] Float_64 ceil(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 ceil(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 ceil(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 ceil(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 ceil(const PackedFloat4_256 &values) noexcept;
}
