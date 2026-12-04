#include "vectorization/v_f64_3/constants.h"

#include "vectorization/v_f64_4/constants.h"

namespace vectorization {
  template <>
  v_f64_3 MaskAll<v_f64_3>() noexcept {
    return MaskAll<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskNone<v_f64_3>() noexcept {
    return MaskNone<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskX<v_f64_3>() noexcept {
    return MaskX<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskXY<v_f64_3>() noexcept {
    return MaskXY<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskXYZ<v_f64_3>() noexcept {
    return MaskXYZ<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskY<v_f64_3>() noexcept {
    return MaskY<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskYZ<v_f64_3>() noexcept {
    return MaskYZ<v_f64_4>().components;
  }

  template <>
  v_f64_3 MaskZ<v_f64_3>() noexcept {
    return MaskZ<v_f64_4>().components;
  }

  template <>
  v_f64_3 DegreeToRadian<v_f64_3>() noexcept {
    return DegreeToRadian<v_f64_4>().components;
  }

  template <>
  v_f64_3 Epsilon<v_f64_3>() noexcept {
    return Epsilon<v_f64_4>().components;
  }

  template <>
  v_f64_3 Half<v_f64_3>() noexcept {
    return Half<v_f64_4>().components;
  }

  template <>
  v_f64_3 Infinity<v_f64_3>() noexcept {
    return Infinity<v_f64_4>().components;
  }

  template <>
  v_f64_3 NegativeInfinity<v_f64_3>() noexcept {
    return NegativeInfinity<v_f64_4>().components;
  }

  template <>
  v_f64_3 NegativeOne<v_f64_3>() noexcept {
    return NegativeOne<v_f64_4>().components;
  }

  template <>
  v_f64_3 NegativeTwo<v_f64_3>() noexcept {
    return NegativeTwo<v_f64_4>().components;
  }

  template <>
  v_f64_3 NegativeZero<v_f64_3>() noexcept {
    return NegativeZero<v_f64_4>().components;
  }

  template <>
  v_f64_3 NotANumber<v_f64_3>() noexcept {
    return NotANumber<v_f64_4>().components;
  }

  template <>
  v_f64_3 One<v_f64_3>() noexcept {
    return One<v_f64_4>().components;
  }

  template <>
  v_f64_3 OneHalf<v_f64_3>() noexcept {
    return OneHalf<v_f64_4>().components;
  }

  template <>
  v_f64_3 OneX<v_f64_3>() noexcept {
    return OneX<v_f64_4>().components;
  }

  template <>
  v_f64_3 OneY<v_f64_3>() noexcept {
    return OneY<v_f64_4>().components;
  }

  template <>
  v_f64_3 OneZ<v_f64_3>() noexcept {
    return OneZ<v_f64_4>().components;
  }

  template <>
  v_f64_3 Pi<v_f64_3>() noexcept {
    return Pi<v_f64_4>().components;
  }

  template <>
  v_f64_3 RadianToDegree<v_f64_3>() noexcept {
    return RadianToDegree<v_f64_4>().components;
  }

  template <>
  v_f64_3 RadianToUniform<v_f64_3>() noexcept {
    return RadianToUniform<v_f64_4>().components;
  }

  template <>
  v_f64_3 ReciprocalPi<v_f64_3>() noexcept {
    return ReciprocalPi<v_f64_4>().components;
  }

  template <>
  v_f64_3 SelfOcclusionEpsilon<v_f64_3>() noexcept {
    return SelfOcclusionEpsilon<v_f64_4>().components;
  }

  template <>
  v_f64_3 Sin45<v_f64_3>() noexcept {
    return Sin45<v_f64_4>().components;
  }

  template <>
  v_f64_3 Two<v_f64_3>() noexcept {
    return Two<v_f64_4>().components;
  }

  template <>
  v_f64_3 Zero<v_f64_3>() noexcept {
    return Zero<v_f64_4>().components;
  }
}
