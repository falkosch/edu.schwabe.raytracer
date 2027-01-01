#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // One 64-bit lane of a vector's division, by the vectors' rule for all lane widths: truncated towards zero, a
  // lane divided by 0 is 0, the lowest signed value divided by -1 is itself; no operand traps (the scalar divide
  // does, as the scalar operator)
  [[nodiscard]] Int_64 divideLane(Int_64 a, Int_64 b) noexcept;
  [[nodiscard]] UInt_64 divideLane(UInt_64 a, UInt_64 b) noexcept;
}
