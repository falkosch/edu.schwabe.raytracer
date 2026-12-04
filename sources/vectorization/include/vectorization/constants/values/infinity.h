#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Infinity() noexcept;

  template <>
  [[nodiscard]] Float_32 Infinity<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Infinity<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Infinity<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Infinity<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Infinity<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Infinity<PackedFloat4_256>() noexcept;
}
