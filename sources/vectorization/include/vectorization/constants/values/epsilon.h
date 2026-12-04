#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Epsilon() noexcept;

  template <>
  [[nodiscard]] Float_32 Epsilon<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Epsilon<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Epsilon<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Epsilon<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Epsilon<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Epsilon<PackedFloat4_256>() noexcept;
}
