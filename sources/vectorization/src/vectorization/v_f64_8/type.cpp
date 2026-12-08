#include "vectorization/v_f64_8/type.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_f64_8::v_f64_8() noexcept : v_f64_8(HalfVectorType(), HalfVectorType()) {
  }

  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-member-init): the lanes stay as they are
  v_f64_8::v_f64_8(Uninitialized /*uninitialized*/) noexcept {
  }

  v_f64_8::v_f64_8(const PackedType &vector) noexcept : components(vector) {
  }

  v_f64_8::v_f64_8(const HalfPackedType &half_to_broadcast) noexcept
      : components{.lo = half_to_broadcast, .hi = half_to_broadcast} {
  }

  v_f64_8::v_f64_8(const HalfVectorType &half_to_broadcast) noexcept : v_f64_8(half_to_broadcast.components) {
  }

  v_f64_8::v_f64_8(const HalfVectorType &lower, const HalfVectorType &upper) noexcept
      : components{.lo = lower.components, .hi = upper.components} {
  }

  v_f64_8::v_f64_8(const ValueType scalar) noexcept : v_f64_8(HalfVectorType(scalar)) {
  }

  v_f64_8::v_f64_8(const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4) noexcept
      : v_f64_8(HalfVectorType(x1, x2, x3, x4), HalfVectorType()) {
  }

  v_f64_8::v_f64_8(
      const ValueType x1, const ValueType x2, const ValueType x3, const ValueType x4, const ValueType x5,
      const ValueType x6, const ValueType x7, const ValueType x8
  ) noexcept
      : v_f64_8(HalfVectorType(x1, x2, x3, x4), HalfVectorType(x5, x6, x7, x8)) {
  }

  // The halves check the alignment.
  v_f64_8::v_f64_8(const ValueType *const values) noexcept
      : v_f64_8(HalfVectorType(values), HalfVectorType(values + HALF_SIZE)) {
  }

  v_f64_8 &v_f64_8::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_f64_8::ValueType &v_f64_8::operator[](const int index) noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_f64_8::ValueType &v_f64_8::operator[](const int index) const noexcept {
    assert(0 <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  v_f64_8::ValueType &v_f64_8::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *>(this)[index];
  }

  const v_f64_8::ValueType &v_f64_8::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *>(this)[index];
  }

  void store(const v_f64_8 &src, v_f64_8 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_f64_8::PackedType));
  }

  void store(const v_f64_8 &src, v_f64_8::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_f64_8::PackedType));
  }

  void store(const v_f64_8 &src, v_f64_8::ValueType *const dst) noexcept {
    store(v_f64_8::HalfVectorType(src.components.lo), dst);
    store(v_f64_8::HalfVectorType(src.components.hi), dst + v_f64_8::HALF_SIZE);
  }
}
