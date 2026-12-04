#include "vectorization/v_f64_4x8.h"

#include "vectorization/v_f64_8/selects.h"

namespace vectorization {
  v_f64_4x8 select(const v_f64_4x8::VectorBoolType &mask, const v_f64_4x8 &onTrue, const v_f64_4x8 &onFalse) noexcept {
    return v_f64_4x8(
        select(mask, onTrue.soaX, onFalse.soaX), select(mask, onTrue.soaY, onFalse.soaY),
        select(mask, onTrue.soaZ, onFalse.soaZ), select(mask, onTrue.soaW, onFalse.soaW)
    );
  }
}
