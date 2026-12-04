#pragma once

#include "vectorization/architecture.h"

#include "component_128i.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] Int_32 component(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X1>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X2>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X3>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X4>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X5>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X6>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X7>(const PackedInts_256 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X8>(const PackedInts_256 &values) noexcept;

  [[nodiscard]] Int_32 x1(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x2(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x3(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x4(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x5(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x6(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x7(const PackedInts_256 &values) noexcept;
  [[nodiscard]] Int_32 x8(const PackedInts_256 &values) noexcept;

  // Component of 16-bit lanes (Index 0 to 15), whatever their signedness
  template <ASizeT Index>
  [[nodiscard]] Int_16 component16(const PackedInts_256 &values) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
    return component16<Index % VectorSizes::X8>(_mm256_extractf128_si256(values, Index / VectorSizes::X8));
  }

  // Component of 8-bit lanes (Index 0 to 31), whatever their signedness
  template <ASizeT Index>
  [[nodiscard]] Int_8 component8(const PackedInts_256 &values) noexcept {
    static_assert(Index < VectorSizes::X32, "Index is out of range");
    return component8<Index % VectorSizes::X16>(_mm256_extractf128_si256(values, Index / VectorSizes::X16));
  }
}
