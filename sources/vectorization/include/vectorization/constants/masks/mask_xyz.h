#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskXYZ() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskXYZ<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskXYZ<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskXYZ<PackedFloat4_256>() noexcept;
}
