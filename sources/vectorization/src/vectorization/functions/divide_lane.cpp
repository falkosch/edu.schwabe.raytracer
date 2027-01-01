#include "vectorization/functions/divide_lane.h"

namespace vectorization {
  Int_64 divideLane(const Int_64 a, const Int_64 b) noexcept {
    if (b == 0) {
      return 0;
    }
    if (b == -1) {
      // (negated as unsigned: the lowest value wraps around to itself, where idiv traps)
      return static_cast<Int_64>(UInt_64{0} - static_cast<UInt_64>(a));
    }
    return a / b;
  }

  UInt_64 divideLane(const UInt_64 a, const UInt_64 b) noexcept {
    return b == 0 ? 0 : a / b;
  }
}
