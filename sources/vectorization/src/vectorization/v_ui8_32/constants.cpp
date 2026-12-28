#include "vectorization/v_ui8_32/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/v_ui8_16/constants.h"

namespace vectorization {
  template <>
  v_ui8_32 Zero<v_ui8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_ui8_32::PackedType>();
#else
    return v_ui8_32(Zero<v_ui8_32::HalfVectorType>());
#endif
  }

  template <>
  v_ui8_32 One<v_ui8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui8_32::PackedType, UInt_8{1}>();
#else
    return v_ui8_32(One<v_ui8_32::HalfVectorType>());
#endif
  }

  template <>
  v_ui8_32 Two<v_ui8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui8_32::PackedType, UInt_8{2}>();
#else
    return v_ui8_32(Two<v_ui8_32::HalfVectorType>());
#endif
  }
}
