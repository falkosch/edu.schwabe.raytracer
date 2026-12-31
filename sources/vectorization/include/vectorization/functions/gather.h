#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // values[indices[i]] in lane i. The indices are lanes as wide as the values, 32 or 64 bits, signed, each an element of
  // the array (nothing is read for no lane, and no lane is masked out). One instruction at the AVX2 level (vgatherdps,
  // vgatherqpd, vpgatherdd, vpgatherqq), a load per lane below it.
  [[nodiscard]] PackedFloat4_128 gather(const Float_32 *values, const PackedInts_128 &indices) noexcept;
  [[nodiscard]] PackedFloat2_128 gather(const Float_64 *values, const PackedInts_128 &indices) noexcept;

  [[nodiscard]] PackedFloat8_256 gather(const Float_32 *values, const PackedInts_256 &indices) noexcept;
  [[nodiscard]] PackedFloat4_256 gather(const Float_64 *values, const PackedInts_256 &indices) noexcept;

  [[nodiscard]] PackedInts_128 gather(const Int_32 *values, const PackedInts_128 &indices) noexcept;
  [[nodiscard]] PackedInts_128 gather(const Int_64 *values, const PackedInts_128 &indices) noexcept;

  [[nodiscard]] PackedInts_256 gather(const Int_32 *values, const PackedInts_256 &indices) noexcept;
  [[nodiscard]] PackedInts_256 gather(const Int_64 *values, const PackedInts_256 &indices) noexcept;
}
