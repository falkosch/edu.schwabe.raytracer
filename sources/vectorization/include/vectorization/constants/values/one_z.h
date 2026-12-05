#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V OneZ() noexcept = delete;

  template <>
  [[nodiscard]] PackedFloat4_128 OneZ<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 OneZ<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 OneZ<PackedFloat4_256>() noexcept;
}
