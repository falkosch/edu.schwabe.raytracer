#include "vectorization/v_f64_8/blends.h"

#include "vectorization/v_i64_8/accessors.h"

namespace vectorization {
  v_f64_8 blendMasked(const v_f64_8 &onBitNotSet, const v_f64_8 &onBitSet, const v_f64_8 &mask) noexcept {
    return v_f64_8(
        blendMasked(lowerHalf(onBitNotSet), lowerHalf(onBitSet), lowerHalf(mask)),
        blendMasked(upperHalf(onBitNotSet), upperHalf(onBitSet), upperHalf(mask))
    );
  }

  v_f64_8
  blendMasked(const v_f64_8 &onBitNotSet, const v_f64_8 &onBitSet, const v_f64_8::VectorBoolType &mask) noexcept {
    return v_f64_8(
        blendMasked(lowerHalf(onBitNotSet), lowerHalf(onBitSet), lowerHalf(mask)),
        blendMasked(upperHalf(onBitNotSet), upperHalf(onBitSet), upperHalf(mask))
    );
  }
}
