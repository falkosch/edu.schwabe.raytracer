#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Half() noexcept;

  template <>
  [[nodiscard]] Float_32 Half<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Half<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Half<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Half<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Half<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Half<PackedFloat4_256>() noexcept;
}
