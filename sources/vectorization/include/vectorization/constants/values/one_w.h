#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V OneW() noexcept = delete;

  template <>
  [[nodiscard]] PackedFloat4_128 OneW<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 OneW<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 OneW<PackedFloat4_256>() noexcept;
}
