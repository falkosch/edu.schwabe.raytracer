#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Convenience function for MaskAll. Return is equivalent to 0.
  template <typename V>
  [[nodiscard]] V MaskNone() noexcept;

  template <>
  [[nodiscard]] bool MaskNone<bool>() noexcept;

  template <>
  [[nodiscard]] Int_8 MaskNone<Int_8>() noexcept;

  template <>
  [[nodiscard]] UInt_8 MaskNone<UInt_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 MaskNone<Int_16>() noexcept;

  template <>
  [[nodiscard]] UInt_16 MaskNone<UInt_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 MaskNone<Int_32>() noexcept;

  template <>
  [[nodiscard]] UInt_32 MaskNone<UInt_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 MaskNone<Int_64>() noexcept;

  template <>
  [[nodiscard]] UInt_64 MaskNone<UInt_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 MaskNone<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 MaskNone<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedInts_128 MaskNone<PackedInts_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 MaskNone<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 MaskNone<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedInts_256 MaskNone<PackedInts_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 MaskNone<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 MaskNone<PackedFloat4_256>() noexcept;
}
