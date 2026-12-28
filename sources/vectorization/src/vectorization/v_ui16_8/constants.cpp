#include "vectorization/v_ui16_8/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_ui16_8 Zero<v_ui16_8>() noexcept {
    return Zero<v_ui16_8::PackedType>();
  }

  template <>
  v_ui16_8 One<v_ui16_8>() noexcept {
    return packedConstant<v_ui16_8::PackedType, UInt_16{1}>();
  }

  template <>
  v_ui16_8 Two<v_ui16_8>() noexcept {
    return packedConstant<v_ui16_8::PackedType, UInt_16{2}>();
  }
}
