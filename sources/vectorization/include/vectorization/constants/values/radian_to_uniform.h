#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T RadianToUniform() noexcept;

  template <>
  [[nodiscard]] Float_32 RadianToUniform<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 RadianToUniform<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 RadianToUniform<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 RadianToUniform<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 RadianToUniform<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 RadianToUniform<PackedFloat4_256>() noexcept;
}
