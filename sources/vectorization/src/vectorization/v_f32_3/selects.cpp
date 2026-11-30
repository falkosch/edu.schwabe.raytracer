#include "vectorization/v_f32_3/selects.h"

#include "vectorization/selects/selects_128i.h"
#include "vectorization/selects/selects_128s.h"
#include "vectorization/selects/selects_scalar.h"

namespace vectorization {
  v_f32_3 select(const bool mask, const v_f32_3 &onTrue, const v_f32_3 &onFalse) noexcept {
    return select(mask, onTrue.components, onFalse.components);
  }

  v_f32_3 select(const v_f32_3::VectorBoolType &mask, const v_f32_3 &onTrue, const v_f32_3 &onFalse) noexcept {
    return select(mask.components, onTrue.components, onFalse.components);
  }

  v_f32_3 select(const v_f32_3 &mask, const v_f32_3 &onTrue, const v_f32_3 &onFalse) noexcept {
    return select(mask.components, onTrue.components, onFalse.components);
  }
}
