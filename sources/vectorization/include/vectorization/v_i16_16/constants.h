#pragma once

#include "type.h"

#include "vectorization/constants/values/negative_one.h"
#include "vectorization/constants/values/negative_two.h"
#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_i16_16 Zero<v_i16_16>() noexcept;

  template <>
  v_i16_16 One<v_i16_16>() noexcept;

  template <>
  v_i16_16 Two<v_i16_16>() noexcept;

  template <>
  v_i16_16 NegativeOne<v_i16_16>() noexcept;

  template <>
  v_i16_16 NegativeTwo<v_i16_16>() noexcept;
}
