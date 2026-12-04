#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 pow(Float_32 base, Float_32 exponent) noexcept;
  [[nodiscard]] Float_64 pow(Float_64 base, Float_64 exponent) noexcept;
}
