#pragma once

#include "type.h"

#include "vectorization/v_ui64_4/constants.h"

// The constants of v_ui64_4 that make sense for three components: no OneW and no masks that name the W lane.
namespace vectorization {
  template <>
  v_ui64_3 MaskAll<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskX<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskXY<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskXYZ<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskY<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskYZ<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 MaskZ<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 One<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 OneX<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 OneY<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 OneZ<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 Two<v_ui64_3>() noexcept;

  template <>
  v_ui64_3 Zero<v_ui64_3>() noexcept;
}
