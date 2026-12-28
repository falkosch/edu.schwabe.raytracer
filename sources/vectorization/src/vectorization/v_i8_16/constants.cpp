#include "vectorization/v_i8_16/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_i8_16 Zero<v_i8_16>() noexcept {
    return Zero<v_i8_16::PackedType>();
  }

  template <>
  v_i8_16 One<v_i8_16>() noexcept {
    return packedConstant<v_i8_16::PackedType, Int_8{1}>();
  }

  template <>
  v_i8_16 Two<v_i8_16>() noexcept {
    return packedConstant<v_i8_16::PackedType, Int_8{2}>();
  }

  template <>
  v_i8_16 NegativeOne<v_i8_16>() noexcept {
    return packedConstant<v_i8_16::PackedType, Int_8{-1}>();
  }

  template <>
  v_i8_16 NegativeTwo<v_i8_16>() noexcept {
    return packedConstant<v_i8_16::PackedType, Int_8{-2}>();
  }
}
