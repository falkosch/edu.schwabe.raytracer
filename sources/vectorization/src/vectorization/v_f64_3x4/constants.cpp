#include "vectorization/v_f64_3x4.h"

#include "vectorization/v_f64_4/constants.h"

namespace vectorization {
  template <>
  v_f64_3x4 Zero<v_f64_3x4>() noexcept {
    return v_f64_3x4(Zero<v_f64_4>(), Zero<v_f64_4>(), Zero<v_f64_4>());
  }
}
