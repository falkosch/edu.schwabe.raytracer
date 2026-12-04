#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskZ() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskZ<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskZ<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskZ<PackedFloat4_256>() noexcept;
}
