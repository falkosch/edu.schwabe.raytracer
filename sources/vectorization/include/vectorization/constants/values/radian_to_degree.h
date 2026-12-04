#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T RadianToDegree() noexcept;

  template <>
  [[nodiscard]] Float_32 RadianToDegree<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 RadianToDegree<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 RadianToDegree<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 RadianToDegree<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 RadianToDegree<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 RadianToDegree<PackedFloat4_256>() noexcept;
}
