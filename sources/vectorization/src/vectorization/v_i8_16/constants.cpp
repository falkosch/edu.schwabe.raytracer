#include "vectorization/v_i8_16/constants.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_i8_16 Zero<v_i8_16>() noexcept {
    return Zero<v_i8_16::PackedType>();
  }

  template <>
  v_i8_16 One<v_i8_16>() noexcept {
    return _mm_abs_epi8(MaskAll<v_i8_16::PackedType>());
  }

  template <>
  v_i8_16 Two<v_i8_16>() noexcept {
    return _mm_add_epi8(One<v_i8_16>().components, One<v_i8_16>().components);
  }

  template <>
  v_i8_16 NegativeOne<v_i8_16>() noexcept {
    return MaskAll<v_i8_16::PackedType>();
  }

  template <>
  v_i8_16 NegativeTwo<v_i8_16>() noexcept {
    return _mm_add_epi8(MaskAll<v_i8_16::PackedType>(), MaskAll<v_i8_16::PackedType>());
  }
}
