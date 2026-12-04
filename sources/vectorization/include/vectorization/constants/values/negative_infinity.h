#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T NegativeInfinity() noexcept;

  template <>
  [[nodiscard]] Float_32 NegativeInfinity<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 NegativeInfinity<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 NegativeInfinity<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 NegativeInfinity<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 NegativeInfinity<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 NegativeInfinity<PackedFloat4_256>() noexcept;
}
