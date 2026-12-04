#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  inline constexpr Float_64 C_PI = 3.1415926535897932384626433832795;
  template <typename T>
  [[nodiscard]] T Pi() noexcept;

  template <>
  [[nodiscard]] Float_32 Pi<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Pi<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Pi<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Pi<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Pi<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Pi<PackedFloat4_256>() noexcept;
}
