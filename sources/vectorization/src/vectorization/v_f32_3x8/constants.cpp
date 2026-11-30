#include "vectorization/v_f32_3x8.h"

#include "vectorization/v_f32_8/constants.h"

namespace vectorization {
  template <>
  v_f32_3x8 Zero<v_f32_3x8>() noexcept {
    return v_f32_3x8(Zero<v_f32_8>(), Zero<v_f32_8>(), Zero<v_f32_8>());
  }
}
