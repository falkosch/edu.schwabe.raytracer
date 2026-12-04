#include "vectorization/v_f32_2/constants.h"

namespace vectorization {
  template <>
  v_f32_2 MaskAll<v_f32_2>() noexcept {
    return MaskAll<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 MaskNone<v_f32_2>() noexcept {
    return MaskNone<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 MaskX<v_f32_2>() noexcept {
    return MaskX<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 MaskXY<v_f32_2>() noexcept {
    return MaskXY<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 MaskY<v_f32_2>() noexcept {
    return MaskY<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 DegreeToRadian<v_f32_2>() noexcept {
    return DegreeToRadian<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Epsilon<v_f32_2>() noexcept {
    return Epsilon<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Half<v_f32_2>() noexcept {
    return Half<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Infinity<v_f32_2>() noexcept {
    return Infinity<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 NegativeInfinity<v_f32_2>() noexcept {
    return NegativeInfinity<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 NegativeOne<v_f32_2>() noexcept {
    return NegativeOne<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 NegativeTwo<v_f32_2>() noexcept {
    return NegativeTwo<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 NegativeZero<v_f32_2>() noexcept {
    return NegativeZero<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 NotANumber<v_f32_2>() noexcept {
    return NotANumber<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 One<v_f32_2>() noexcept {
    return One<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 OneHalf<v_f32_2>() noexcept {
    return OneHalf<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 OneX<v_f32_2>() noexcept {
    return OneX<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 OneY<v_f32_2>() noexcept {
    return OneY<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Pi<v_f32_2>() noexcept {
    return Pi<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 RadianToDegree<v_f32_2>() noexcept {
    return RadianToDegree<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 RadianToUniform<v_f32_2>() noexcept {
    return RadianToUniform<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 ReciprocalPi<v_f32_2>() noexcept {
    return ReciprocalPi<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 SelfOcclusionEpsilon<v_f32_2>() noexcept {
    return SelfOcclusionEpsilon<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Sin45<v_f32_2>() noexcept {
    return Sin45<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Two<v_f32_2>() noexcept {
    return Two<v_f32_2::PackedType>();
  }

  template <>
  v_f32_2 Zero<v_f32_2>() noexcept {
    return Zero<v_f32_2::PackedType>();
  }
}
