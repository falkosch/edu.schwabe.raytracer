#include "vectorization/v_f64_4/selects.h"

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
#include "vectorization/selects/selects_256d.h"
#else
#include "vectorization/selects/selects_128d.h"
#endif

namespace vectorization {
  v_f64_4 select(const bool mask, const v_f64_4 &onTrue, const v_f64_4 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }

  v_f64_4 select(const v_f64_4::VectorBoolType &mask, const v_f64_4 &onTrue, const v_f64_4 &onFalse) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return select(mask.components, onTrue.components, onFalse.components);
#else
    return {
        {select(mask.components.lo, onTrue.components.lo, onFalse.components.lo),
         select(mask.components.hi, onTrue.components.hi, onFalse.components.hi)}
    };
#endif
  }

  v_f64_4 select(const v_f64_4 &mask, const v_f64_4 &onTrue, const v_f64_4 &onFalse) noexcept {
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
