#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <typename T>
  [[nodiscard]] T Zero() noexcept;

  template <>
  [[nodiscard]] bool Zero() noexcept;

  template <>
  [[nodiscard]] Int_8 Zero<Int_8>() noexcept;

  template <>
  [[nodiscard]] UInt_8 Zero<UInt_8>() noexcept;

  template <>
  [[nodiscard]] Int_16 Zero<Int_16>() noexcept;

  template <>
  [[nodiscard]] UInt_16 Zero<UInt_16>() noexcept;

  template <>
  [[nodiscard]] Int_32 Zero<Int_32>() noexcept;

  template <>
  [[nodiscard]] UInt_32 Zero<UInt_32>() noexcept;

  template <>
  [[nodiscard]] Int_64 Zero<Int_64>() noexcept;

  template <>
  [[nodiscard]] UInt_64 Zero<UInt_64>() noexcept;

  template <>
  [[nodiscard]] Float_32 Zero<Float_32>() noexcept;

  template <>
  [[nodiscard]] Float_64 Zero<Float_64>() noexcept;

  template <>
  [[nodiscard]] PackedInts_128 Zero<PackedInts_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_128 Zero<PackedFloat4_128>() noexcept;

  template <>
  [[nodiscard]] PackedFloat2_128 Zero<PackedFloat2_128>() noexcept;

  template <>
  [[nodiscard]] PackedInts_256 Zero<PackedInts_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat8_256 Zero<PackedFloat8_256>() noexcept;

  template <>
  [[nodiscard]] PackedFloat4_256 Zero<PackedFloat4_256>() noexcept;
}
