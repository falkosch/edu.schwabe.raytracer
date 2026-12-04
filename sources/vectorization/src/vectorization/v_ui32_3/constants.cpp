#include "vectorization/v_ui32_3/constants.h"

namespace vectorization {
  template <>
  v_ui32_3 MaskAll<v_ui32_3>() noexcept {
    return MaskAll<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskX<v_ui32_3>() noexcept {
    return MaskX<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskXY<v_ui32_3>() noexcept {
    return MaskXY<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskXYZ<v_ui32_3>() noexcept {
    return MaskXYZ<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskY<v_ui32_3>() noexcept {
    return MaskY<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskYZ<v_ui32_3>() noexcept {
    return MaskYZ<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 MaskZ<v_ui32_3>() noexcept {
    return MaskZ<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 One<v_ui32_3>() noexcept {
    return One<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 OneX<v_ui32_3>() noexcept {
    return OneX<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 OneY<v_ui32_3>() noexcept {
    return OneY<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 OneZ<v_ui32_3>() noexcept {
    return OneZ<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 Two<v_ui32_3>() noexcept {
    return Two<v_ui32_4>().components;
  }

  template <>
  v_ui32_3 Zero<v_ui32_3>() noexcept {
    return Zero<v_ui32_4>().components;
  }
}
