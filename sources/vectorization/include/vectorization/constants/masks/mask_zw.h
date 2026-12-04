#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskZW() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskZW<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskZW<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskZW<PackedFloat4_256>() noexcept;
}
