#include "vectorization/v_i16_8/type.h"

#include "vectorization/constants/values/zero.h"

#include <cassert>
#include <cstdint>

namespace vectorization {
  v_i16_8::v_i16_8() noexcept : components(Zero<PackedType>()) {
  }

  v_i16_8::v_i16_8(const PackedType &vector) noexcept : components(vector) {
  }

  v_i16_8::v_i16_8(const ValueType scalar) noexcept : components(_mm_set1_epi16(scalar)) {
  }

  v_i16_8::v_i16_8(
      const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4, const ValueType x5,
      const ValueType x6, const ValueType x7, const ValueType x8
  ) noexcept
      : components(_mm_setr_epi16(x1, x2, x3, x4, x5, x6, x7, x8)) {
  }

  v_i16_8::v_i16_8(const ValueType *const values) noexcept
      : components(::_mm_load_si128(reinterpret_cast<const PackedType *>(values))) {
    assert(reinterpret_cast<std::uintptr_t>(values) % XMM_ALIGNMENT == 0);
  }

  v_i16_8 &v_i16_8::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_i16_8::ValueType &v_i16_8::operator[](const int index) noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_i16_8::ValueType &v_i16_8::operator[](const int index) const noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  v_i16_8::ValueType &v_i16_8::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_i16_8::ValueType &v_i16_8::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  void store(const v_i16_8 &src, v_i16_8 *const dst) noexcept {
    dst->components = src.components;
  }

  void store(const v_i16_8 &src, v_i16_8::PackedType *const dst) noexcept {
    *dst = src.components;
  }

  void store(const v_i16_8 &src, v_i16_8::ValueType *const dst) noexcept {
    ::_mm_store_si128(reinterpret_cast<v_i16_8::PackedType *>(dst), src.components);
  }
}
