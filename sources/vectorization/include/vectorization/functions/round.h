#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 round(Float_32 value) noexcept;
  [[nodiscard]] Float_64 round(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 round(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 round(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 round(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 round(const PackedFloat4_256 &values) noexcept;
}
