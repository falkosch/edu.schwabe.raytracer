#include "vectorization/v_f64_4x4.h"

#include "vectorization/v_f64_4/selects.h"

namespace vectorization {
  v_f64_4x4 select(const v_f64_4x4::VectorBoolType &mask, const v_f64_4x4 &onTrue, const v_f64_4x4 &onFalse) noexcept {
    return v_f64_4x4(
        select(mask, onTrue.soaX, onFalse.soaX), select(mask, onTrue.soaY, onFalse.soaY),
        select(mask, onTrue.soaZ, onFalse.soaZ), select(mask, onTrue.soaW, onFalse.soaW)
    );
  }
}
