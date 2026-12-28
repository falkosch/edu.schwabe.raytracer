#include "vectorization/v_i8_32/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/v_i8_16/constants.h"

namespace vectorization {
  template <>
  v_i8_32 Zero<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_i8_32::PackedType>();
#else
    return v_i8_32(Zero<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 One<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i8_32::PackedType, Int_8{1}>();
#else
    return v_i8_32(One<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 Two<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i8_32::PackedType, Int_8{2}>();
#else
    return v_i8_32(Two<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 NegativeOne<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i8_32::PackedType, Int_8{-1}>();
#else
    return v_i8_32(NegativeOne<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 NegativeTwo<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i8_32::PackedType, Int_8{-2}>();
#else
    return v_i8_32(NegativeTwo<v_i8_32::HalfVectorType>());
#endif
  }
}
