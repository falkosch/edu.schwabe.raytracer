#pragma once

#include "type.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui8_32 Zero<v_ui8_32>() noexcept;

  template <>
  v_ui8_32 One<v_ui8_32>() noexcept;

  template <>
  v_ui8_32 Two<v_ui8_32>() noexcept;
}
