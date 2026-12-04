#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] Int_32 component(const PackedInts_128 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::X>(const PackedInts_128 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::Y>(const PackedInts_128 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::Z>(const PackedInts_128 &values) noexcept;

  template <>
  [[nodiscard]] Int_32 component<VectorIndices::W>(const PackedInts_128 &values) noexcept;

  [[nodiscard]] Int_32 x(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 y(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 z(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 w(const PackedInts_128 &values) noexcept;

  [[nodiscard]] Int_32 x1(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 x2(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 x3(const PackedInts_128 &values) noexcept;
  [[nodiscard]] Int_32 x4(const PackedInts_128 &values) noexcept;

  // Component of 16-bit lanes (Index 0 to 7), whatever their signedness
  template <ASizeT Index>
  [[nodiscard]] Int_16 component16(const PackedInts_128 &values) noexcept {
    static_assert(Index < VectorSizes::X8, "Index is out of range");
    return static_cast<Int_16>(_mm_extract_epi16(values, Index));
  }

  // Component of 8-bit lanes (Index 0 to 15), whatever their signedness
  template <ASizeT Index>
  [[nodiscard]] Int_8 component8(const PackedInts_128 &values) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
    return static_cast<Int_8>(_mm_extract_epi8(values, Index));
  }
}
