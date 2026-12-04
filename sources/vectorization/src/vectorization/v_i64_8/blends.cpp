#include "vectorization/v_i64_8/blends.h"

namespace vectorization {
  v_i64_8 blendMasked(const v_i64_8 &onBitNotSet, const v_i64_8 &onBitSet, const v_i64_8 &mask) noexcept {
    return v_i64_8(
        blendMasked(lowerHalf(onBitNotSet), lowerHalf(onBitSet), lowerHalf(mask)),
        blendMasked(upperHalf(onBitNotSet), upperHalf(onBitSet), upperHalf(mask))
    );
  }
}
