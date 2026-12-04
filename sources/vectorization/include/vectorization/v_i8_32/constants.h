#pragma once

#include "type.h"

#include "vectorization/constants/values/negative_one.h"
#include "vectorization/constants/values/negative_two.h"
#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_i8_32 Zero<v_i8_32>() noexcept;

  template <>
  v_i8_32 One<v_i8_32>() noexcept;

  template <>
  v_i8_32 Two<v_i8_32>() noexcept;

  template <>
  v_i8_32 NegativeOne<v_i8_32>() noexcept;

  template <>
  v_i8_32 NegativeTwo<v_i8_32>() noexcept;
}
