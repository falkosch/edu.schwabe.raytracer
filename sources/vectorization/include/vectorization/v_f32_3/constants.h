#pragma once

#include "type.h"

#include "vectorization/constants.h"

// The constants of v_f32_4 that make sense for three components: no OneW and no masks that name the W lane.
namespace vectorization {
  template <>
  v_f32_3 MaskAll<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskNone<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskX<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskXY<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskXYZ<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskY<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskYZ<v_f32_3>() noexcept;

  template <>
  v_f32_3 MaskZ<v_f32_3>() noexcept;

  template <>
  v_f32_3 DegreeToRadian<v_f32_3>() noexcept;

  template <>
  v_f32_3 Epsilon<v_f32_3>() noexcept;

  template <>
  v_f32_3 Half<v_f32_3>() noexcept;

  template <>
  v_f32_3 Infinity<v_f32_3>() noexcept;

  template <>
  v_f32_3 NegativeInfinity<v_f32_3>() noexcept;

  template <>
  v_f32_3 NegativeOne<v_f32_3>() noexcept;

  template <>
  v_f32_3 NegativeTwo<v_f32_3>() noexcept;

  template <>
  v_f32_3 NegativeZero<v_f32_3>() noexcept;

  template <>
  v_f32_3 NotANumber<v_f32_3>() noexcept;

  template <>
  v_f32_3 One<v_f32_3>() noexcept;

  template <>
  v_f32_3 OneHalf<v_f32_3>() noexcept;

  template <>
  v_f32_3 OneX<v_f32_3>() noexcept;

  template <>
  v_f32_3 OneY<v_f32_3>() noexcept;

  template <>
  v_f32_3 OneZ<v_f32_3>() noexcept;

  template <>
  v_f32_3 Pi<v_f32_3>() noexcept;

  template <>
  v_f32_3 RadianToDegree<v_f32_3>() noexcept;

  template <>
  v_f32_3 RadianToUniform<v_f32_3>() noexcept;

  template <>
  v_f32_3 ReciprocalPi<v_f32_3>() noexcept;

  template <>
  v_f32_3 SelfOcclusionEpsilon<v_f32_3>() noexcept;

  template <>
  v_f32_3 Sin45<v_f32_3>() noexcept;

  template <>
  v_f32_3 Two<v_f32_3>() noexcept;

  template <>
  v_f32_3 Zero<v_f32_3>() noexcept;
}
