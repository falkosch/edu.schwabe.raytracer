#include "vectorization/v_i16_16/constants.h"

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
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_srli_epi16(MaskAll<v_i16_16::PackedType>(), 15);
#else
    return v_i16_16(One<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 Two<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_slli_epi16(One<v_i16_16>().components, 1);
#else
    return v_i16_16(Two<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 NegativeOne<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskAll<v_i16_16::PackedType>();
#else
    return v_i16_16(NegativeOne<v_i16_16::HalfVectorType>());
#endif
  }

  template <>
  v_i16_16 NegativeTwo<v_i16_16>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_slli_epi16(MaskAll<v_i16_16::PackedType>(), 1);
#else
    return v_i16_16(NegativeTwo<v_i16_16::HalfVectorType>());
#endif
  }
}
