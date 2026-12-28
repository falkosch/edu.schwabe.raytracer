#pragma once

#include "type.h"

#include "vectorization/constants/values/negative_one.h"
#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_i64_8 NegativeOne<v_i64_8>() noexcept;

  template <>
  v_i64_8 One<v_i64_8>() noexcept;

  template <>
  v_i64_8 Zero<v_i64_8>() noexcept;

  // OneX to OneW: 1 in that component of both halves
  template <>
  v_i64_8 OneX<v_i64_8>() noexcept;

  template <>
  v_i64_8 OneY<v_i64_8>() noexcept;

  template <>
  v_i64_8 OneZ<v_i64_8>() noexcept;

  template <>
  v_i64_8 OneW<v_i64_8>() noexcept;
}
