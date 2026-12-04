#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskX() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskX<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 MaskX<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskX<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskX<PackedFloat4_256>() noexcept;
}
