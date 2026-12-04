#include "vectorization/v_f32_3x4.h"

#include "vectorization/v_f32_4/constants.h"

namespace vectorization {
  template <>
  v_f32_3x4 Zero<v_f32_3x4>() noexcept {
    return v_f32_3x4(Zero<v_f32_4>(), Zero<v_f32_4>(), Zero<v_f32_4>());
  }
}
