#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T NotANumber() noexcept;

  template <>
  [[nodiscard]] Float_32 NotANumber<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 NotANumber<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 NotANumber<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 NotANumber<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 NotANumber<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 NotANumber<PackedFloat4_256>() noexcept;
}
