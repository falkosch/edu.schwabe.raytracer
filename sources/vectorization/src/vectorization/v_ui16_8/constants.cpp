#include "vectorization/v_ui16_8/constants.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_ui16_8 Zero<v_ui16_8>() noexcept {
    return Zero<v_ui16_8::PackedType>();
  }

  template <>
  v_ui16_8 One<v_ui16_8>() noexcept {
    return _mm_srli_epi16(MaskAll<v_ui16_8::PackedType>(), 15);
  }

  template <>
  v_ui16_8 Two<v_ui16_8>() noexcept {
    return _mm_slli_epi16(One<v_ui16_8>().components, 1);
  }
}
