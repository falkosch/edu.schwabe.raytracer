#include "vectorization/v_ui64_2.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  v_ui64_2 MaskAll<v_ui64_2>() noexcept {
    return MaskAll<v_ui64_2::PackedType>();
  }

  template <>
  v_ui64_2 MaskX<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, ~UInt_64{0}, true, false>();
  }

  template <>
  v_ui64_2 MaskY<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, ~UInt_64{0}, false, true>();
  }

  template <>
  v_ui64_2 MaskXY<v_ui64_2>() noexcept {
    return MaskAll<v_ui64_2>();
  }

  template <>
  v_ui64_2 Zero<v_ui64_2>() noexcept {
    return Zero<v_ui64_2::PackedType>();
  }

  template <>
  v_ui64_2 One<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, UInt_64{1}>();
  }

  template <>
  v_ui64_2 Two<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, UInt_64{2}>();
  }

  template <>
  v_ui64_2 OneX<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, UInt_64{1}, true, false>();
  }

  template <>
  v_ui64_2 OneY<v_ui64_2>() noexcept {
    return packedConstant<v_ui64_2::PackedType, UInt_64{1}, false, true>();
  }
}
