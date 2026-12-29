#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // Byte by byte, each by the highest bit of the mask's byte (see blend_masked_128i.h)
  [[nodiscard]] PackedInts_256
  blendMasked(const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask) noexcept;

  // Lanes of 16, 32 and 64 bits, each by its mask's highest bit, whatever the others are
  [[nodiscard]] PackedInts_256
  blendMasked16(const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask) noexcept;
  [[nodiscard]] PackedInts_256
  blendMasked32(const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask) noexcept;
  [[nodiscard]] PackedInts_256
  blendMasked64(const PackedInts_256 &onBitNotSet, const PackedInts_256 &onBitSet, const PackedInts_256 &mask) noexcept;
}
