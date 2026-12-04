#pragma once

#include "type.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui64_8 One<v_ui64_8>() noexcept;

  template <>
  v_ui64_8 Zero<v_ui64_8>() noexcept;
}
