#include "vectorization/v_i16_8/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_i16_8 Zero<v_i16_8>() noexcept {
    return Zero<v_i16_8::PackedType>();
  }

  template <>
  v_i16_8 One<v_i16_8>() noexcept {
    return packedConstant<v_i16_8::PackedType, Int_16{1}>();
  }

  template <>
  v_i16_8 Two<v_i16_8>() noexcept {
    return packedConstant<v_i16_8::PackedType, Int_16{2}>();
  }

  template <>
  v_i16_8 NegativeOne<v_i16_8>() noexcept {
    return packedConstant<v_i16_8::PackedType, Int_16{-1}>();
  }

  template <>
  v_i16_8 NegativeTwo<v_i16_8>() noexcept {
    return packedConstant<v_i16_8::PackedType, Int_16{-2}>();
  }
}
