#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T ReciprocalPi() noexcept;

  template <>
  [[nodiscard]] Float_32 ReciprocalPi<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 ReciprocalPi<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 ReciprocalPi<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 ReciprocalPi<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 ReciprocalPi<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 ReciprocalPi<PackedFloat4_256>() noexcept;
}
