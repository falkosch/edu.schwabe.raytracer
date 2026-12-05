#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V OneY() noexcept = delete;

  template <>
  [[nodiscard]] PackedFloat4_128 OneY<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 OneY<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 OneY<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 OneY<PackedFloat4_256>() noexcept;
}
