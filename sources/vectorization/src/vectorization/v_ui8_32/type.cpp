#include "vectorization/v_ui8_32/type.h"

#include "vectorization/v_ui8_32/accessors.h"

#include "vectorization/constants/values/zero.h"

#include <cassert>
#include <cstdint>

namespace vectorization {
  v_ui8_32::v_ui8_32() noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(Zero<PackedType>())
#else
      : components{Zero<HalfPackedType>(), Zero<HalfPackedType>()}
#endif
  {
  }

  v_ui8_32::v_ui8_32(const PackedType &vector) noexcept : components(vector) {
  }

  v_ui8_32::v_ui8_32(const HalfPackedType &half_to_broadcast) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set_m128i(half_to_broadcast, half_to_broadcast))
#else
      : components{half_to_broadcast, half_to_broadcast}
#endif
  {
  }

  v_ui8_32::v_ui8_32(const HalfVectorType &half_to_broadcast) noexcept : v_ui8_32(half_to_broadcast.components) {
  }

  v_ui8_32::v_ui8_32(const HalfVectorType &lower, const HalfVectorType &upper) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set_m128i(upper.components, lower.components))
#else
      : components{lower.components, upper.components}
#endif
  {
  }

  v_ui8_32::v_ui8_32(const ValueType scalar) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_set1_epi8(static_cast<char>(scalar)))
#else
      : v_ui8_32(HalfVectorType(scalar))
#endif
  {
  }

  v_ui8_32::v_ui8_32(
      const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4, const ValueType x5,
      const ValueType x6, const ValueType x7, const ValueType x8, const ValueType x9, const ValueType x10,
      const ValueType x11, const ValueType x12, const ValueType x13, const ValueType x14, const ValueType x15,
      const ValueType x16, const ValueType x17, const ValueType x18, const ValueType x19, const ValueType x20,
      const ValueType x21, const ValueType x22, const ValueType x23, const ValueType x24, const ValueType x25,
      const ValueType x26, const ValueType x27, const ValueType x28, const ValueType x29, const ValueType x30,
      const ValueType x31, const ValueType x32
  ) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_setr_epi8(
            static_cast<char>(x1), static_cast<char>(x2), static_cast<char>(x3), static_cast<char>(x4),
            static_cast<char>(x5), static_cast<char>(x6), static_cast<char>(x7), static_cast<char>(x8),
            static_cast<char>(x9), static_cast<char>(x10), static_cast<char>(x11), static_cast<char>(x12),
            static_cast<char>(x13), static_cast<char>(x14), static_cast<char>(x15), static_cast<char>(x16),
            static_cast<char>(x17), static_cast<char>(x18), static_cast<char>(x19), static_cast<char>(x20),
            static_cast<char>(x21), static_cast<char>(x22), static_cast<char>(x23), static_cast<char>(x24),
            static_cast<char>(x25), static_cast<char>(x26), static_cast<char>(x27), static_cast<char>(x28),
            static_cast<char>(x29), static_cast<char>(x30), static_cast<char>(x31), static_cast<char>(x32)
        ))
#else
      : v_ui8_32(
            HalfVectorType(x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15, x16),
            HalfVectorType(x17, x18, x19, x20, x21, x22, x23, x24, x25, x26, x27, x28, x29, x30, x31, x32)
        )
#endif
  {
  }

  v_ui8_32::v_ui8_32(const ValueType *const values) noexcept
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(::_mm256_load_si256(reinterpret_cast<const PackedType *>(values)))
#else
      : v_ui8_32(HalfVectorType(values), HalfVectorType(values + HALF_SIZE))
#endif
  {
    assert(reinterpret_cast<std::uintptr_t>(values) % alignof(PackedType) == 0);
  }

  v_ui8_32 &v_ui8_32::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_ui8_32::ValueType &v_ui8_32::operator[](const int index) noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui8_32::ValueType &v_ui8_32::operator[](const int index) const noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  v_ui8_32::ValueType &v_ui8_32::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui8_32::ValueType &v_ui8_32::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  void store(const v_ui8_32 &src, v_ui8_32 *const dst) noexcept {
    dst->components = src.components;
  }

  void store(const v_ui8_32 &src, v_ui8_32::PackedType *const dst) noexcept {
    *dst = src.components;
  }

  void store(const v_ui8_32 &src, v_ui8_32::ValueType *const dst) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    ::_mm256_store_si256(reinterpret_cast<v_ui8_32::PackedType *>(dst), src.components);
#else
    store(lowerHalf(src), dst);
    store(upperHalf(src), dst + v_ui8_32::HALF_SIZE);
#endif
  }
}
