#include "vectorization/v_f32_4x8.h"

#include "vectorization/v_f32_8/constants.h"

namespace vectorization {
  template <>
  v_f32_4x8 Zero<v_f32_4x8>() noexcept {
    return v_f32_4x8(Zero<v_f32_8>(), Zero<v_f32_8>(), Zero<v_f32_8>(), Zero<v_f32_8>());
  }
}
