#pragma once

#include "type.h"

#include "vectorization/constants/values/one.h"
#include "vectorization/constants/values/one_w.h"
#include "vectorization/constants/values/one_x.h"
#include "vectorization/constants/values/one_y.h"
#include "vectorization/constants/values/one_z.h"
#include "vectorization/constants/values/two.h"
#include "vectorization/constants/values/zero.h"

namespace vectorization {
  template <>
  v_ui32_8 Zero<v_ui32_8>() noexcept;

  template <>
  v_ui32_8 One<v_ui32_8>() noexcept;

  template <>
  v_ui32_8 Two<v_ui32_8>() noexcept;

  // OneX to OneW: 1 in that component of both halves
  template <>
  v_ui32_8 OneX<v_ui32_8>() noexcept;

  template <>
  v_ui32_8 OneY<v_ui32_8>() noexcept;

  template <>
  v_ui32_8 OneZ<v_ui32_8>() noexcept;

  template <>
  v_ui32_8 OneW<v_ui32_8>() noexcept;
}
