#pragma once

#include "api.h"

#include "vectorization/constants.h"

namespace vectorization {
  template <>
  v_f64_4x8 Zero<v_f64_4x8>() noexcept;
}
