#pragma once

#include "type.h"

#include "vectorization/v_ui32_4/constants.h"

// The constants of v_ui32_4 that make sense for two components: none that name the Z or W lane.
namespace vectorization {
  template <>
  v_ui32_2 MaskAll<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 MaskX<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 MaskXY<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 MaskY<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 One<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 OneX<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 OneY<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 Two<v_ui32_2>() noexcept;

  template <>
  v_ui32_2 Zero<v_ui32_2>() noexcept;
}
