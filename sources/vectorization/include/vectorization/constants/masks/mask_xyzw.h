#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskXYZW() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskXYZW<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskXYZW<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskXYZW<PackedFloat4_256>() noexcept;
}
