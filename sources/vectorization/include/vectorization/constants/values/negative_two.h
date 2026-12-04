#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T NegativeTwo() noexcept;

  template <>
  [[nodiscard]] Int_8 NegativeTwo<Int_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 NegativeTwo<Int_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 NegativeTwo<Int_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 NegativeTwo<Int_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 NegativeTwo<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 NegativeTwo<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 NegativeTwo<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 NegativeTwo<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 NegativeTwo<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 NegativeTwo<PackedFloat4_256>() noexcept;
}
