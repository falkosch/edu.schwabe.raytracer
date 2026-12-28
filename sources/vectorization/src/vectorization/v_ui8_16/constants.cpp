#include "vectorization/v_ui8_16/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_ui8_16 Zero<v_ui8_16>() noexcept {
    return Zero<v_ui8_16::PackedType>();
  }

  template <>
  v_ui8_16 One<v_ui8_16>() noexcept {
    return packedConstant<v_ui8_16::PackedType, UInt_8{1}>();
  }

  template <>
  v_ui8_16 Two<v_ui8_16>() noexcept {
    return packedConstant<v_ui8_16::PackedType, UInt_8{2}>();
  }
}
