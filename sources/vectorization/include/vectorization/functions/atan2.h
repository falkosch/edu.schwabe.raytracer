#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 atan2(Float_32 x, Float_32 y) noexcept;
  [[nodiscard]] Float_64 atan2(Float_64 x, Float_64 y) noexcept;
}
