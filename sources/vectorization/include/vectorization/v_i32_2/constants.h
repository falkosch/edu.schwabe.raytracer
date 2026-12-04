#pragma once

#include "type.h"

#include "vectorization/v_i32_4/constants.h"

// The constants of v_i32_4 that make sense for two components: none that name the Z or W lane.
namespace vectorization {
  template <>
  v_i32_2 MaskAll<v_i32_2>() noexcept;

  template <>
  v_i32_2 MaskX<v_i32_2>() noexcept;

  template <>
  v_i32_2 MaskXY<v_i32_2>() noexcept;

  template <>
  v_i32_2 MaskY<v_i32_2>() noexcept;

  template <>
  v_i32_2 NegativeOne<v_i32_2>() noexcept;

  template <>
  v_i32_2 NegativeTwo<v_i32_2>() noexcept;

  template <>
  v_i32_2 One<v_i32_2>() noexcept;

  template <>
  v_i32_2 OneX<v_i32_2>() noexcept;

  template <>
  v_i32_2 OneY<v_i32_2>() noexcept;

  template <>
  v_i32_2 Two<v_i32_2>() noexcept;

  template <>
  v_i32_2 Zero<v_i32_2>() noexcept;
}
