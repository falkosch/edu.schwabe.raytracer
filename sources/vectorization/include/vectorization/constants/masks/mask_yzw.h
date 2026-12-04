#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskYZW() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskYZW<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskYZW<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskYZW<PackedFloat4_256>() noexcept;
}
