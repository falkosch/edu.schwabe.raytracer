#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 floor(Float_32 value) noexcept;
  [[nodiscard]] Float_64 floor(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 floor(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 floor(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 floor(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 floor(const PackedFloat4_256 &values) noexcept;
}
