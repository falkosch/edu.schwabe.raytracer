#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T NegativeOne() noexcept;

  template <>
  [[nodiscard]] Int_8 NegativeOne<Int_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 NegativeOne<Int_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 NegativeOne<Int_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 NegativeOne<Int_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 NegativeOne<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 NegativeOne<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 NegativeOne<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 NegativeOne<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 NegativeOne<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 NegativeOne<PackedFloat4_256>() noexcept;
}
