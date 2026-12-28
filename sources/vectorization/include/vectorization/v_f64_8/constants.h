#pragma once

#include "type.h"

#include "vectorization/constants.h"

namespace vectorization {
  template <>
  v_f64_8 DegreeToRadian<v_f64_8>() noexcept;

  template <>
  v_f64_8 Epsilon<v_f64_8>() noexcept;

  template <>
  v_f64_8 Half<v_f64_8>() noexcept;

  template <>
  v_f64_8 Infinity<v_f64_8>() noexcept;

  template <>
  v_f64_8 NegativeInfinity<v_f64_8>() noexcept;

  template <>
  v_f64_8 NegativeOne<v_f64_8>() noexcept;

  template <>
  v_f64_8 NegativeTwo<v_f64_8>() noexcept;

  template <>
  v_f64_8 NegativeZero<v_f64_8>() noexcept;

  template <>
  v_f64_8 NotANumber<v_f64_8>() noexcept;

  template <>
  v_f64_8 One<v_f64_8>() noexcept;

  template <>
  v_f64_8 OneHalf<v_f64_8>() noexcept;

  template <>
  v_f64_8 Pi<v_f64_8>() noexcept;

  template <>
  v_f64_8 RadianToDegree<v_f64_8>() noexcept;

  template <>
  v_f64_8 RadianToUniform<v_f64_8>() noexcept;

  template <>
  v_f64_8 ReciprocalPi<v_f64_8>() noexcept;

  template <>
  v_f64_8 SelfOcclusionEpsilon<v_f64_8>() noexcept;

  template <>
  v_f64_8 Sin45<v_f64_8>() noexcept;

  template <>
  v_f64_8 Two<v_f64_8>() noexcept;

  template <>
  v_f64_8 Zero<v_f64_8>() noexcept;

  template <>
  v_f64_8 MaskAll<v_f64_8>() noexcept;

  template <>
  v_f64_8 MaskNone<v_f64_8>() noexcept;

  // OneX to OneW: 1 in that component of both halves
  template <>
  v_f64_8 OneX<v_f64_8>() noexcept;

  template <>
  v_f64_8 OneY<v_f64_8>() noexcept;

  template <>
  v_f64_8 OneZ<v_f64_8>() noexcept;

  template <>
  v_f64_8 OneW<v_f64_8>() noexcept;
}
