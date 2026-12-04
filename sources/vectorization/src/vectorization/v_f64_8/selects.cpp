#include "vectorization/v_f64_8/selects.h"

#include "vectorization/v_f64_8/accessors.h"

#include "vectorization/v_f64_4/selects.h"
#include "vectorization/v_i64_8/accessors.h"

namespace vectorization {
  v_f64_8 select(const bool mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }

  v_f64_8 select(const v_f64_8::VectorBoolType &mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept {
    return v_f64_8(
        select(lowerHalf(mask), lowerHalf(onTrue), lowerHalf(onFalse)),
        select(upperHalf(mask), upperHalf(onTrue), upperHalf(onFalse))
    );
  }

  v_f64_8 select(const v_f64_8 &mask, const v_f64_8 &onTrue, const v_f64_8 &onFalse) noexcept {
    return v_f64_8(
        select(lowerHalf(mask), lowerHalf(onTrue), lowerHalf(onFalse)),
        select(upperHalf(mask), upperHalf(onTrue), upperHalf(onFalse))
    );
  }
}
