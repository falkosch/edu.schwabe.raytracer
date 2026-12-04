#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 rsqrt(Float_32 value) noexcept;
  [[nodiscard]] Float_64 rsqrt(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 rsqrt(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 rsqrt(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 rsqrt(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 rsqrt(const PackedFloat4_256 &values) noexcept;
}
