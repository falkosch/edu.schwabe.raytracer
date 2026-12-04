#include "vectorization/v_ui8_16/constants.h"

#include "vectorization/constants/masks/mask_all.h"

namespace vectorization {
  template <>
  v_ui8_16 Zero<v_ui8_16>() noexcept {
    return Zero<v_ui8_16::PackedType>();
  }

  template <>
  v_ui8_16 One<v_ui8_16>() noexcept {
    return _mm_abs_epi8(MaskAll<v_ui8_16::PackedType>());
  }

  template <>
  v_ui8_16 Two<v_ui8_16>() noexcept {
    return _mm_add_epi8(One<v_ui8_16>().components, One<v_ui8_16>().components);
  }
}
