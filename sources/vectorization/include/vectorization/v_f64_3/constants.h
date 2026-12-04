#pragma once

#include "type.h"

#include "vectorization/constants.h"

// The constants of v_f64_4 that make sense for three components: no OneW and no masks that name the W lane.
namespace vectorization {
  template <>
  v_f64_3 MaskAll<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskNone<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskX<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskXY<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskXYZ<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskY<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskYZ<v_f64_3>() noexcept;

  template <>
  v_f64_3 MaskZ<v_f64_3>() noexcept;

  template <>
  v_f64_3 DegreeToRadian<v_f64_3>() noexcept;

  template <>
  v_f64_3 Epsilon<v_f64_3>() noexcept;

  template <>
  v_f64_3 Half<v_f64_3>() noexcept;

  template <>
  v_f64_3 Infinity<v_f64_3>() noexcept;

  template <>
  v_f64_3 NegativeInfinity<v_f64_3>() noexcept;

  template <>
  v_f64_3 NegativeOne<v_f64_3>() noexcept;

  template <>
  v_f64_3 NegativeTwo<v_f64_3>() noexcept;

  template <>
  v_f64_3 NegativeZero<v_f64_3>() noexcept;

  template <>
  v_f64_3 NotANumber<v_f64_3>() noexcept;

  template <>
  v_f64_3 One<v_f64_3>() noexcept;

  template <>
  v_f64_3 OneHalf<v_f64_3>() noexcept;

  template <>
  v_f64_3 OneX<v_f64_3>() noexcept;

  template <>
  v_f64_3 OneY<v_f64_3>() noexcept;

  template <>
  v_f64_3 OneZ<v_f64_3>() noexcept;

  template <>
  v_f64_3 Pi<v_f64_3>() noexcept;

  template <>
  v_f64_3 RadianToDegree<v_f64_3>() noexcept;

  template <>
  v_f64_3 RadianToUniform<v_f64_3>() noexcept;

  template <>
  v_f64_3 ReciprocalPi<v_f64_3>() noexcept;

  template <>
  v_f64_3 SelfOcclusionEpsilon<v_f64_3>() noexcept;

  template <>
  v_f64_3 Sin45<v_f64_3>() noexcept;

  template <>
  v_f64_3 Two<v_f64_3>() noexcept;

  template <>
  v_f64_3 Zero<v_f64_3>() noexcept;
}
