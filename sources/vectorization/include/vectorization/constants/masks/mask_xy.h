#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskXY() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskXY<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 MaskXY<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskXY<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskXY<PackedFloat4_256>() noexcept;
}
