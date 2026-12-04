#include "vectorization/v_f64_3/selects.h"

#include "vectorization/v_f64_4/selects.h"

namespace vectorization {
  v_f64_3 select(const bool mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept {
    return select(mask, v_f64_4(onTrue.components), v_f64_4(onFalse.components)).components;
  }

  v_f64_3 select(const v_f64_3::VectorBoolType &mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept {
    return select(v_i64_4(mask.components), v_f64_4(onTrue.components), v_f64_4(onFalse.components)).components;
  }

  v_f64_3 select(const v_f64_3 &mask, const v_f64_3 &onTrue, const v_f64_3 &onFalse) noexcept {
    return select(v_f64_4(mask.components), v_f64_4(onTrue.components), v_f64_4(onFalse.components)).components;
  }
}
