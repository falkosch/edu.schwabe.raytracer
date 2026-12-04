#pragma once

#include "vectorization/architecture.h"

#include "replace_component_128i.h"

namespace vectorization {
  template <ASizeT Index>
  [[nodiscard]] PackedInts_256 replaceComponent(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X1>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X2>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X3>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X4>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X5>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X6>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X7>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  template <>
  [[nodiscard]] PackedInts_256
  replaceComponent<VectorIndices::X8>(const PackedInts_256 &values, Int_32 replacement) noexcept;

  [[nodiscard]] PackedInts_256 replaceX1(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX2(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX3(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX4(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX5(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX6(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX7(const PackedInts_256 &values, Int_32 replacement) noexcept;
  [[nodiscard]] PackedInts_256 replaceX8(const PackedInts_256 &values, Int_32 replacement) noexcept;

  [[nodiscard]] PackedInts_256
  replaceComponent(const PackedInts_256 &values, const PackedInts_256 &replacement, ASizeT index) noexcept;
  [[nodiscard]] PackedInts_256
  replaceComponent(const PackedInts_256 &values, Int_32 replacement, ASizeT index) noexcept;

  // Replaces a component of 16-bit lanes (Index 0 to 15)
  template <ASizeT Index>
  [[nodiscard]] PackedInts_256 replaceComponent16(const PackedInts_256 &values, const Int_16 replacement) noexcept {
    static_assert(Index < VectorSizes::X16, "Index is out of range");
    constexpr auto HalfIndex = Index / VectorSizes::X8;
    return _mm256_insertf128_si256(
        values, replaceComponent16<Index % VectorSizes::X8>(_mm256_extractf128_si256(values, HalfIndex), replacement),
        HalfIndex
    );
  }

  // Replaces a component of 8-bit lanes (Index 0 to 31)
  template <ASizeT Index>
  [[nodiscard]] PackedInts_256 replaceComponent8(const PackedInts_256 &values, const Int_8 replacement) noexcept {
    static_assert(Index < VectorSizes::X32, "Index is out of range");
    constexpr auto HalfIndex = Index / VectorSizes::X16;
    return _mm256_insertf128_si256(
        values, replaceComponent8<Index % VectorSizes::X16>(_mm256_extractf128_si256(values, HalfIndex), replacement),
        HalfIndex
    );
  }
}
