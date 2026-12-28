#include "vectorization/v_i16_16/constants.h"

#include "vectorization/constants/packed_constant.h"

#include "vectorization/constants/masks/mask_all.h"
#include "vectorization/v_i16_8/constants.h"

namespace vectorization {
  template <>
  v_i16_16 Zero<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_i16_16::PackedType>();
#else
    return v_i16_16(Zero<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 One<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i16_16::PackedType, Int_16{1}>();
#else
    return v_i16_16(One<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 Two<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i16_16::PackedType, Int_16{2}>();
#else
    return v_i16_16(Two<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 NegativeOne<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i16_16::PackedType, Int_16{-1}>();
#else
    return v_i16_16(NegativeOne<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 NegativeTwo<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i16_16::PackedType, Int_16{-2}>();
#else
    return v_i16_16(NegativeTwo<v_i16_16::HalfVectorType>());
#endif
  }
}
