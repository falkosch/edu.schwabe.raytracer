#include "vectorization/v_ui8_16/type.h"

#include "vectorization/constants/values/zero.h"

#include <cassert>
#include <cstdint>

namespace vectorization {
  v_ui8_16::v_ui8_16() noexcept : components(Zero<PackedType>()) {
  }

  v_ui8_16::v_ui8_16(const PackedType &vector) noexcept : components(vector) {
  }

  v_ui8_16::v_ui8_16(const ValueType scalar) noexcept : components(_mm_set1_epi8(static_cast<char>(scalar))) {
  }

  v_ui8_16::v_ui8_16(
      const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4, const ValueType x5,
      const ValueType x6, const ValueType x7, const ValueType x8, const ValueType x9, const ValueType x10,
      const ValueType x11, const ValueType x12, const ValueType x13, const ValueType x14, const ValueType x15,
      const ValueType x16
  ) noexcept
      : components(_mm_setr_epi8(
            static_cast<char>(x1), static_cast<char>(x2), static_cast<char>(x3), static_cast<char>(x4),
            static_cast<char>(x5), static_cast<char>(x6), static_cast<char>(x7), static_cast<char>(x8),
            static_cast<char>(x9), static_cast<char>(x10), static_cast<char>(x11), static_cast<char>(x12),
            static_cast<char>(x13), static_cast<char>(x14), static_cast<char>(x15), static_cast<char>(x16)
        )) {
  }

  v_ui8_16::v_ui8_16(const ValueType *const values) noexcept
      : components(::_mm_load_si128(reinterpret_cast<const PackedType *>(values))) {
    assert(reinterpret_cast<std::uintptr_t>(values) % XMM_ALIGNMENT == 0);
  }

  v_ui8_16 &v_ui8_16::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_ui8_16::ValueType &v_ui8_16::operator[](const int index) noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui8_16::ValueType &v_ui8_16::operator[](const int index) const noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  v_ui8_16::ValueType &v_ui8_16::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_ui8_16::ValueType &v_ui8_16::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  void store(const v_ui8_16 &src, v_ui8_16 *const dst) noexcept {
    dst->components = src.components;
  }

  void store(const v_ui8_16 &src, v_ui8_16::PackedType *const dst) noexcept {
    *dst = src.components;
  }

  void store(const v_ui8_16 &src, v_ui8_16::ValueType *const dst) noexcept {
    ::_mm_store_si128(reinterpret_cast<v_ui8_16::PackedType *>(dst), src.components);
  }
}
