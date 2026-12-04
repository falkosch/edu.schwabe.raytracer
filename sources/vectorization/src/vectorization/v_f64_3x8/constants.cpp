#include "vectorization/v_f64_3x8.h"

#include "vectorization/v_f64_8/constants.h"

namespace vectorization {
  template <>
  v_f64_3x8 Zero<v_f64_3x8>() noexcept {
    return v_f64_3x8(Zero<v_f64_8>(), Zero<v_f64_8>(), Zero<v_f64_8>());
  }
}
