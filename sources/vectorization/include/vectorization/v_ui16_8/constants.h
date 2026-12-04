#pragma once

#include "type.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui16_8 Zero<v_ui16_8>() noexcept;

  template <>
  v_ui16_8 One<v_ui16_8>() noexcept;

  template <>
  v_ui16_8 Two<v_ui16_8>() noexcept;
}
