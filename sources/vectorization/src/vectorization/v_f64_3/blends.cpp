#include "vectorization/v_f64_3/blends.h"

namespace vectorization {
  v_f64_3 x_yz(const v_f64_3 &a, const v_f64_3 &b) noexcept {
    return x_yzw(v_f64_4(a.components), v_f64_4(b.components)).components;
  }

  v_f64_3 blendMasked(const v_f64_3 &onBitNotSet, const v_f64_3 &onBitSet, const v_f64_3 &mask) noexcept {
    return blendMasked(v_f64_4(onBitNotSet.components), v_f64_4(onBitSet.components), v_f64_4(mask.components))
        .components;
  }

  v_f64_3
  blendMasked(const v_f64_3 &onBitNotSet, const v_f64_3 &onBitSet, const v_f64_3::VectorBoolType &mask) noexcept {
    return blendMasked(v_f64_4(onBitNotSet.components), v_f64_4(onBitSet.components), v_i64_4(mask.components))
        .components;
  }
}
