#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 sin(Float_32 value) noexcept;
  [[nodiscard]] Float_64 sin(Float_64 value) noexcept;
}
