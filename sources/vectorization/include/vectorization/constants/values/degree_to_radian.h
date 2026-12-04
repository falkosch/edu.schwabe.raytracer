#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T DegreeToRadian() noexcept;

  template <>
  [[nodiscard]] Float_32 DegreeToRadian<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 DegreeToRadian<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 DegreeToRadian<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 DegreeToRadian<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 DegreeToRadian<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 DegreeToRadian<PackedFloat4_256>() noexcept;
}
