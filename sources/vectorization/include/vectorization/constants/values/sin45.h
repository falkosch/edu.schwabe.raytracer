#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Sin45() noexcept;

  template <>
  [[nodiscard]] Float_32 Sin45<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Sin45<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Sin45<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Sin45<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Sin45<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Sin45<PackedFloat4_256>() noexcept;
}
