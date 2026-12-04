#pragma once

#include "type.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui16_16 Zero<v_ui16_16>() noexcept;

  template <>
  v_ui16_16 One<v_ui16_16>() noexcept;

  template <>
  v_ui16_16 Two<v_ui16_16>() noexcept;
}
