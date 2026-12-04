#include "vectorization/v_f32_8/selects.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/selects/selects_256s.h"
#else
#include "vectorization/selects/selects_128s.h"
#endif

namespace vectorization {
  v_f32_8 select(const bool mask, const v_f32_8 &onTrue, const v_f32_8 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }

  v_f32_8 select(const v_f32_8::VectorBoolType &mask, const v_f32_8 &onTrue, const v_f32_8 &onFalse) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return select(mask.components, onTrue.components, onFalse.components);
#else
    return {
        {select(mask.components.lo, onTrue.components.lo, onFalse.components.lo),
         select(mask.components.hi, onTrue.components.hi, onFalse.components.hi)}
    };
#endif
  }

  v_f32_8 select(const v_f32_8 &mask, const v_f32_8 &onTrue, const v_f32_8 &onFalse) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return select(mask.components, onTrue.components, onFalse.components);
#else
    return {
        {select(mask.components.lo, onTrue.components.lo, onFalse.components.lo),
         select(mask.components.hi, onTrue.components.hi, onFalse.components.hi)}
    };
#endif
  }
}
