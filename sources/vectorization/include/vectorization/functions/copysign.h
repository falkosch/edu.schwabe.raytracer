#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 copySign(Float_32 value) noexcept;
  [[nodiscard]] Float_64 copySign(Float_64 value) noexcept;

  [[nodiscard]] PackedFloat4_128 copySign(const PackedFloat4_128 &values) noexcept;
  [[nodiscard]] PackedFloat2_128 copySign(const PackedFloat2_128 &values) noexcept;

  [[nodiscard]] PackedFloat8_256 copySign(const PackedFloat8_256 &values) noexcept;
  [[nodiscard]] PackedFloat4_256 copySign(const PackedFloat4_256 &values) noexcept;
}
