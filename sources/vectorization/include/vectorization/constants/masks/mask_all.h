#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename V>
  [[nodiscard]] V MaskAll() noexcept;

  template <>
  [[nodiscard]] bool MaskAll<bool>() noexcept;

  template <>
  [[nodiscard]] Int_8 MaskAll<Int_8>() noexcept;

  template <>
  [[nodiscard]] UInt_8 MaskAll<UInt_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 MaskAll<Int_16>() noexcept;

  template <>
  [[nodiscard]] UInt_16 MaskAll<UInt_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 MaskAll<Int_32>() noexcept;

  template <>
  [[nodiscard]] UInt_32 MaskAll<UInt_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 MaskAll<Int_64>() noexcept;

  template <>
  [[nodiscard]] UInt_64 MaskAll<UInt_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 MaskAll<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 MaskAll<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedInts_128 MaskAll<PackedInts_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskAll<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 MaskAll<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedInts_256 MaskAll<PackedInts_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskAll<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskAll<PackedFloat4_256>() noexcept;
}
