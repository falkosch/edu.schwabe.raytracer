#include "vectorization/selects/selects_256i.h"

namespace vectorization {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedInts_256 select(const bool mask, const PackedInts_256 &onTrue, const PackedInts_256 &onFalse) noexcept {
    return mask ? onTrue : onFalse;
  }
#endif
}
