#include "vectorization/v_i32_2/constants.h"

namespace vectorization {
  template <>
  v_i32_2 MaskAll<v_i32_2>() noexcept {
    return MaskAll<v_i32_4>().components;
  }

  template <>
  v_i32_2 MaskX<v_i32_2>() noexcept {
    return MaskX<v_i32_4>().components;
  }

  template <>
  v_i32_2 MaskXY<v_i32_2>() noexcept {
    return MaskXY<v_i32_4>().components;
  }

  template <>
  v_i32_2 MaskY<v_i32_2>() noexcept {
    return MaskY<v_i32_4>().components;
  }

  template <>
  v_i32_2 NegativeOne<v_i32_2>() noexcept {
    return NegativeOne<v_i32_4>().components;
  }

  template <>
  v_i32_2 NegativeTwo<v_i32_2>() noexcept {
    return NegativeTwo<v_i32_4>().components;
  }

  template <>
  v_i32_2 One<v_i32_2>() noexcept {
    return One<v_i32_4>().components;
  }

  template <>
  v_i32_2 OneX<v_i32_2>() noexcept {
    return OneX<v_i32_4>().components;
  }

  template <>
  v_i32_2 OneY<v_i32_2>() noexcept {
    return OneY<v_i32_4>().components;
  }

  template <>
  v_i32_2 Two<v_i32_2>() noexcept {
    return Two<v_i32_4>().components;
  }

  template <>
  v_i32_2 Zero<v_i32_2>() noexcept {
    return Zero<v_i32_4>().components;
  }
}
