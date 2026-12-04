#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskYZ() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskYZ<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskYZ<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskYZ<PackedFloat4_256>() noexcept;
}
