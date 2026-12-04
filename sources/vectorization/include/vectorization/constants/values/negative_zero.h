#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T NegativeZero() noexcept;

  template <>
  [[nodiscard]] Float_32 NegativeZero<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 NegativeZero<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 NegativeZero<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 NegativeZero<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 NegativeZero<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 NegativeZero<PackedFloat4_256>() noexcept;
}
