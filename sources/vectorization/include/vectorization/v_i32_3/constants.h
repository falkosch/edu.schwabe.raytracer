#pragma once

#include "type.h"

#include "vectorization/v_i32_4/constants.h"

// The constants of v_i32_4 that make sense for three components: no OneW and no masks that name the W lane.
namespace vectorization {
  template <>
  v_i32_3 MaskAll<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskX<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskXY<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskXYZ<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskY<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskYZ<v_i32_3>() noexcept;

  template <>
  v_i32_3 MaskZ<v_i32_3>() noexcept;

  template <>
  v_i32_3 NegativeOne<v_i32_3>() noexcept;

  template <>
  v_i32_3 NegativeTwo<v_i32_3>() noexcept;

  template <>
  v_i32_3 One<v_i32_3>() noexcept;

  template <>
  v_i32_3 OneX<v_i32_3>() noexcept;

  template <>
  v_i32_3 OneY<v_i32_3>() noexcept;

  template <>
  v_i32_3 OneZ<v_i32_3>() noexcept;

  template <>
  v_i32_3 Two<v_i32_3>() noexcept;

  template <>
  v_i32_3 Zero<v_i32_3>() noexcept;
}
