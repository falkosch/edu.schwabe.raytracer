#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Two() noexcept;

  template <>
  [[nodiscard]] Int_8 Two<Int_8>() noexcept;

  template <>
  [[nodiscard]] UInt_8 Two<UInt_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 Two<Int_16>() noexcept;

  template <>
  [[nodiscard]] UInt_16 Two<UInt_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 Two<Int_32>() noexcept;

  template <>
  [[nodiscard]] UInt_32 Two<UInt_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 Two<Int_64>() noexcept;

  template <>
  [[nodiscard]] UInt_64 Two<UInt_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 Two<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Two<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Two<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Two<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Two<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Two<PackedFloat4_256>() noexcept;
}
