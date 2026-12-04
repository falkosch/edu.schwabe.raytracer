#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  [[nodiscard]] Float_32 exp(Float_32 value) noexcept;
  [[nodiscard]] Float_64 exp(Float_64 value) noexcept;
}
