#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  // The angle of the point (x, y) in [-pi, pi]: 0 along +x, pi / 2 along +y. x comes first, unlike std::atan2(y, x)!
  [[nodiscard]] Float_32 atan2(Float_32 x, Float_32 y) noexcept;
  [[nodiscard]] Float_64 atan2(Float_64 x, Float_64 y) noexcept;
}
