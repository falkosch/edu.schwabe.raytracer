#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Checks whether 'v' is a NaN
  [[nodiscard]] bool isNaN(Float_32 value) noexcept;
  [[nodiscard]] bool isNaN(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 isNaN(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 isNaN(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 isNaN(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 isNaN(const PackedFloat4_256 &values) noexcept;

  // Checks whether 'a' is NaN or 'b' is a NaN value
  [[nodiscard]] bool isNaN(Float_32 a, Float_32 b) noexcept;
  [[nodiscard]] bool isNaN(Float_64 a, Float_64 b) noexcept;

  [[nodiscard]] PackedFloat4_128 isNaN(const PackedFloat4_128 &a, const PackedFloat4_128 &b) noexcept;
  [[nodiscard]] PackedFloat2_128 isNaN(const PackedFloat2_128 &a, const PackedFloat2_128 &b) noexcept;

  [[nodiscard]] PackedFloat8_256 isNaN(const PackedFloat8_256 &a, const PackedFloat8_256 &b) noexcept;
  [[nodiscard]] PackedFloat4_256 isNaN(const PackedFloat4_256 &a, const PackedFloat4_256 &b) noexcept;
}
