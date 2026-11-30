#pragma once

#include "api.h"

#include "vectorization/constants.h"

namespace vectorization {
  template <>
  v_f32_3x8 Zero<v_f32_3x8>() noexcept;
}
