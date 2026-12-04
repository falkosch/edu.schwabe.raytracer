#include "vectorization/v_ui32_2/constants.h"

namespace vectorization {
  template <>
  v_ui32_2 MaskAll<v_ui32_2>() noexcept {
    return MaskAll<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 MaskX<v_ui32_2>() noexcept {
    return MaskX<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 MaskXY<v_ui32_2>() noexcept {
    return MaskXY<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 MaskY<v_ui32_2>() noexcept {
    return MaskY<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 One<v_ui32_2>() noexcept {
    return One<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 OneX<v_ui32_2>() noexcept {
    return OneX<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 OneY<v_ui32_2>() noexcept {
    return OneY<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 Two<v_ui32_2>() noexcept {
    return Two<v_ui32_4>().components;
  }

  template <>
  v_ui32_2 Zero<v_ui32_2>() noexcept {
    return Zero<v_ui32_4>().components;
  }
}
