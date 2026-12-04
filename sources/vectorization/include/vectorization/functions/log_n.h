#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 logN(Float_32 value, Float_32 base) noexcept;
  [[nodiscard]] Float_64 logN(Float_64 value, Float_64 base) noexcept;
}
