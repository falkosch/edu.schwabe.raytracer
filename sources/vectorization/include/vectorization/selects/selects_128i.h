#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] PackedInts_128 select(bool mask, const PackedInts_128 &onTrue, const PackedInts_128 &onFalse) noexcept;

  [[nodiscard]] PackedInts_128
  select(const PackedInts_128 &mask, const PackedInts_128 &onTrue, const PackedInts_128 &onFalse) noexcept;
}
