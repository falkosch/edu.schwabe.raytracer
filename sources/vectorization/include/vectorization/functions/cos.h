#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 cos(Float_32 value) noexcept;
  [[nodiscard]] Float_64 cos(Float_64 value) noexcept;
}
