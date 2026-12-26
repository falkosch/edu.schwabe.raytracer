#include "vectorization/functions/atan2.h"

#include <cmath>

namespace vectorization {
  // The library's x first, the standard library's y first
  Float_32 atan2(const Float_32 x, const Float_32 y) noexcept {
    return std::atan2(y, x);
  }

  Float_64 atan2(const Float_64 x, const Float_64 y) noexcept {
    return std::atan2(y, x);
  }
}
