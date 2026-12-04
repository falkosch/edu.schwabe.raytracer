#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] PackedInts_128 replaceComponent(const PackedInts_128 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_128
  replaceComponent<VectorIndices::X>(const PackedInts_128 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_128
  replaceComponent<VectorIndices::Y>(const PackedInts_128 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_128
  replaceComponent<VectorIndices::Z>(const PackedInts_128 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_128
  replaceComponent<VectorIndices::W>(const PackedInts_128 &values, Int_32 replacement) noexcept;

  [[nodiscard]] PackedInts_128 replaceX(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceY(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceZ(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceW(const PackedInts_128 &values, Int_32 replacement) noexcept;

  [[nodiscard]] PackedInts_128 replaceX1(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceX2(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceX3(const PackedInts_128 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_128 replaceX4(const PackedInts_128 &values, Int_32 replacement) noexcept;

  [[nodiscard]] PackedInts_128
  replaceComponent(const PackedInts_128 &values, const PackedInts_128 &replacement, ASizeT index) noexcept;
  [[nodiscard]] PackedInts_128
  replaceComponent(const PackedInts_128 &values, Int_32 replacement, ASizeT index) noexcept;

  // Replaces a component of 16-bit lanes (Index 0 to 7)
  template <ASizeT Index>
  [[nodiscard]] PackedInts_128 replaceComponent16(const PackedInts_128 &values, const Int_16 replacement) noexcept {
    static_assert(Index < VectorSizes::X8, "Index is out of range");
    return _mm_insert_epi16(values, replacement, Index);
  }

  // Replaces a component of 8-bit lanes (Index 0 to 15)
  template <ASizeT Index>
  [[nodiscard]] PackedInts_128 replaceComponent8(const PackedInts_128 &values, const Int_8 replacement) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
    return _mm_insert_epi8(values, replacement, Index);
  }
}
