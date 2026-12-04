#pragma once

#include "api.h"

#include "vectorization/constants.h"

namespace vectorization {
  template <>
  v_f64_3x4 Zero<v_f64_3x4>() noexcept;
}
