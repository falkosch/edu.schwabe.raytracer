#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Byte by byte, each by the highest bit of the mask's byte: for lanes of 8 bits, and for masks whose lanes are all
  // ones or all zeros, as the comparisons' are
  [[nodiscard]] PackedInts_128
  blendMasked(const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask) noexcept;

  // Lanes of 16, 32 and 64 bits, each by its mask's highest bit, whatever the others are
  [[nodiscard]] PackedInts_128
  blendMasked16(const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask) noexcept;
  [[nodiscard]] PackedInts_128
  blendMasked32(const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask) noexcept;
  [[nodiscard]] PackedInts_128
  blendMasked64(const PackedInts_128 &onBitNotSet, const PackedInts_128 &onBitSet, const PackedInts_128 &mask) noexcept;
}
