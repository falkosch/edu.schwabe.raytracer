#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskY() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskY<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 MaskY<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskY<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskY<PackedFloat4_256>() noexcept;
}
