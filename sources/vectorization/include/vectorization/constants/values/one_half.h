#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // One and a half, 1.5 (a half is Half)
  template <typename T>
  [[nodiscard]] T OneHalf() noexcept;

  template <>
  [[nodiscard]] Float_32 OneHalf<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 OneHalf<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 OneHalf<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 OneHalf<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 OneHalf<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 OneHalf<PackedFloat4_256>() noexcept;
}
