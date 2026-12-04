#include "vectorization/v_i16_8/constants.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_i16_8 Zero<v_i16_8>() noexcept {
    return Zero<v_i16_8::PackedType>();
  }

  template <>
  v_i16_8 One<v_i16_8>() noexcept {
    return _mm_srli_epi16(MaskAll<v_i16_8::PackedType>(), 15);
  }

  template <>
  v_i16_8 Two<v_i16_8>() noexcept {
    return _mm_slli_epi16(One<v_i16_8>().components, 1);
  }

  template <>
  v_i16_8 NegativeOne<v_i16_8>() noexcept {
    return MaskAll<v_i16_8::PackedType>();
  }

  template <>
  v_i16_8 NegativeTwo<v_i16_8>() noexcept {
    return _mm_slli_epi16(MaskAll<v_i16_8::PackedType>(), 1);
  }
}
