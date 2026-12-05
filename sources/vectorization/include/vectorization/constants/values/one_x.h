#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V OneX() noexcept = delete;

  template <>
  [[nodiscard]] PackedFloat4_128 OneX<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 OneX<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 OneX<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 OneX<PackedFloat4_256>() noexcept;
}
