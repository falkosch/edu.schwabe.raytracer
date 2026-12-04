#include "vectorization/v_i32_3/constants.h"

namespace vectorization {
  template <>
  v_i32_3 MaskAll<v_i32_3>() noexcept {
    return MaskAll<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskX<v_i32_3>() noexcept {
    return MaskX<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskXY<v_i32_3>() noexcept {
    return MaskXY<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskXYZ<v_i32_3>() noexcept {
    return MaskXYZ<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskY<v_i32_3>() noexcept {
    return MaskY<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskYZ<v_i32_3>() noexcept {
    return MaskYZ<v_i32_4>().components;
  }

  template <>
  v_i32_3 MaskZ<v_i32_3>() noexcept {
    return MaskZ<v_i32_4>().components;
  }

  template <>
  v_i32_3 NegativeOne<v_i32_3>() noexcept {
    return NegativeOne<v_i32_4>().components;
  }

  template <>
  v_i32_3 NegativeTwo<v_i32_3>() noexcept {
    return NegativeTwo<v_i32_4>().components;
  }

  template <>
  v_i32_3 One<v_i32_3>() noexcept {
    return One<v_i32_4>().components;
  }

  template <>
  v_i32_3 OneX<v_i32_3>() noexcept {
    return OneX<v_i32_4>().components;
  }

  template <>
  v_i32_3 OneY<v_i32_3>() noexcept {
    return OneY<v_i32_4>().components;
  }

  template <>
  v_i32_3 OneZ<v_i32_3>() noexcept {
    return OneZ<v_i32_4>().components;
  }

  template <>
  v_i32_3 Two<v_i32_3>() noexcept {
    return Two<v_i32_4>().components;
  }

  template <>
  v_i32_3 Zero<v_i32_3>() noexcept {
    return Zero<v_i32_4>().components;
  }
}
