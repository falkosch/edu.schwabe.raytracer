#pragma once

#include "type.h"

#include "vectorization/constants.h"

// The constants of v_f32_4 that make sense for two components: none that name the Z or W lane.
namespace vectorization {
  template <>
  v_f32_2 MaskAll<v_f32_2>() noexcept;

  template <>
  v_f32_2 MaskNone<v_f32_2>() noexcept;

  template <>
  v_f32_2 MaskX<v_f32_2>() noexcept;

  template <>
  v_f32_2 MaskXY<v_f32_2>() noexcept;

  template <>
  v_f32_2 MaskY<v_f32_2>() noexcept;

  template <>
  v_f32_2 DegreeToRadian<v_f32_2>() noexcept;

  template <>
  v_f32_2 Epsilon<v_f32_2>() noexcept;

  template <>
  v_f32_2 Half<v_f32_2>() noexcept;

  template <>
  v_f32_2 Infinity<v_f32_2>() noexcept;

  template <>
  v_f32_2 NegativeInfinity<v_f32_2>() noexcept;

  template <>
  v_f32_2 NegativeOne<v_f32_2>() noexcept;

  template <>
  v_f32_2 NegativeTwo<v_f32_2>() noexcept;

  template <>
  v_f32_2 NegativeZero<v_f32_2>() noexcept;

  template <>
  v_f32_2 NotANumber<v_f32_2>() noexcept;

  template <>
  v_f32_2 One<v_f32_2>() noexcept;

  template <>
  v_f32_2 OneHalf<v_f32_2>() noexcept;

  template <>
  v_f32_2 OneX<v_f32_2>() noexcept;

  template <>
  v_f32_2 OneY<v_f32_2>() noexcept;

  template <>
  v_f32_2 Pi<v_f32_2>() noexcept;

  template <>
  v_f32_2 RadianToDegree<v_f32_2>() noexcept;

  template <>
  v_f32_2 RadianToUniform<v_f32_2>() noexcept;

  template <>
  v_f32_2 ReciprocalPi<v_f32_2>() noexcept;

  template <>
  v_f32_2 SelfOcclusionEpsilon<v_f32_2>() noexcept;

  template <>
  v_f32_2 Sin45<v_f32_2>() noexcept;

  template <>
  v_f32_2 Two<v_f32_2>() noexcept;

  template <>
  v_f32_2 Zero<v_f32_2>() noexcept;
}
