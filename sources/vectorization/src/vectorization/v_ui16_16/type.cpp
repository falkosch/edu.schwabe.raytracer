#include "vectorization/v_ui16_16/type.h"

#include "vectorization/v_ui16_16/accessors.h"

#include "vectorization/constants/values/zero.h"

#include <cassert>
#include <cstdint>

namespace vectorization {
  v_ui16_16::v_ui16_16() noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(Zero<PackedType>())
#else
      : components{Zero<HalfPackedType>(), Zero<HalfPackedType>()}
#endif
  {
  }

  v_ui16_16::v_ui16_16(const PackedType &vector) noexcept : components(vector) {
  }

  v_ui16_16::v_ui16_16(const HalfPackedType &half_to_broadcast) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set_m128i(half_to_broadcast, half_to_broadcast))
#else
      : components{half_to_broadcast, half_to_broadcast}
#endif
  {
  }

  v_ui16_16::v_ui16_16(const HalfVectorType &half_to_broadcast) noexcept : v_ui16_16(half_to_broadcast.components) {
  }

  v_ui16_16::v_ui16_16(const HalfVectorType &lower, const HalfVectorType &upper) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set_m128i(upper.components, lower.components))
#else
      : components{lower.components, upper.components}
#endif
  {
  }

  v_ui16_16::v_ui16_16(const ValueType scalar) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set1_epi16(static_cast<short>(scalar)))
#else
      : v_ui16_16(HalfVectorType(scalar))
#endif
  {
  }

  v_ui16_16::v_ui16_16(
      const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4, const ValueType x5,
      const ValueType x6, const ValueType x7, const ValueType x8, const ValueType x9, const ValueType x10,
      const ValueType x11, const ValueType x12, const ValueType x13, const ValueType x14, const ValueType x15,
      const ValueType x16
  ) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_setr_epi16(
            static_cast<short>(x1), static_cast<short>(x2), static_cast<short>(x3), static_cast<short>(x4),
            static_cast<short>(x5), static_cast<short>(x6), static_cast<short>(x7), static_cast<short>(x8),
            static_cast<short>(x9), static_cast<short>(x10), static_cast<short>(x11), static_cast<short>(x12),
            static_cast<short>(x13), static_cast<short>(x14), static_cast<short>(x15), static_cast<short>(x16)
        ))
#else
      : v_ui16_16(HalfVectorType(x1, x2, x3, x4, x5, x6, x7, x8), HalfVectorType(x9, x10, x11, x12, x13, x14, x15, x16))
#endif
  {
  }

  v_ui16_16::v_ui16_16(const ValueType *const values) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(::_mm256_load_si256(reinterpret_cast<const PackedType *>(values)))
#else
      : v_ui16_16(HalfVectorType(values), HalfVectorType(values + HALF_SIZE))
#endif
  {
    assert(reinterpret_cast<std::uintptr_t>(values) % alignof(PackedType) == 0);
  }

  v_ui16_16 &v_ui16_16::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_ui16_16::ValueType &v_ui16_16::operator[](const int index) noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui16_16::ValueType &v_ui16_16::operator[](const int index) const noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  v_ui16_16::ValueType &v_ui16_16::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui16_16::ValueType &v_ui16_16::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  void store(const v_ui16_16 &src, v_ui16_16 *const dst) noexcept {
    dst->components = src.components;
  }

  void store(const v_ui16_16 &src, v_ui16_16::PackedType *const dst) noexcept {
    *dst = src.components;
  }

  void store(const v_ui16_16 &src, v_ui16_16::ValueType *const dst) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    ::_mm256_store_si256(reinterpret_cast<v_ui16_16::PackedType *>(dst), src.components);
#else
    store(lowerHalf(src), dst);
    store(upperHalf(src), dst + v_ui16_16::HALF_SIZE);
#endif
  }
}
