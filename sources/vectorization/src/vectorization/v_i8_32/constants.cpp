#include "vectorization/v_i8_32/constants.h"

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
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_abs_epi8(MaskAll<v_i8_32::PackedType>());
#else
    return v_i8_32(One<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 Two<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_add_epi8(One<v_i8_32>().components, One<v_i8_32>().components);
#else
    return v_i8_32(Two<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 NegativeOne<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return MaskAll<v_i8_32::PackedType>();
#else
    return v_i8_32(NegativeOne<v_i8_32::HalfVectorType>());
#endif
  }

  template <>
  v_i8_32 NegativeTwo<v_i8_32>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX2
    return _mm256_add_epi8(MaskAll<v_i8_32::PackedType>(), MaskAll<v_i8_32::PackedType>());
#else
    return v_i8_32(NegativeTwo<v_i8_32::HalfVectorType>());
#endif
  }
}
