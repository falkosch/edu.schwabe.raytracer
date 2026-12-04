#include "vectorization/v_f32_2/type.h"

#include "vectorization/constants/values.h"
#include "vectorization/functions/broadcast.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_f32_2::v_f32_2() noexcept : components(Zero<PackedType>()) {
  }

  v_f32_2::v_f32_2(const PackedType &vector) noexcept : components(vector) {
  }

  v_f32_2::v_f32_2(const ValueType scalar) noexcept : components(broadcast(scalar)) {
  }

  v_f32_2::v_f32_2(const ValueType x, const ValueType y) noexcept
      : components(_mm_set_ps(Zero<ValueType>(), Zero<ValueType>(), y, x)) {
  }

  v_f32_2::v_f32_2(const PackedType *const vector) noexcept : components() {
    std::memcpy(&this->components, vector, sizeof(PackedType));
  }

  v_f32_2::v_f32_2(const VectorType *const vector) noexcept : components() {
    std::memcpy(&this->components, &vector->components, sizeof(PackedType));
  }

  // x and y as one 64-bit load: nothing past the second float is read
  v_f32_2::v_f32_2(const ValueType *const values) noexcept
      : components(_mm_castpd_ps(_mm_load_sd(reinterpret_cast<const double *>(values)))) {
  }

  v_f32_2 &v_f32_2::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_f32_2::ValueType &v_f32_2::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f32_2::ValueType &v_f32_2::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  v_f32_2::ValueType &v_f32_2::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f32_2::ValueType &v_f32_2::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  void store(const v_f32_2 &src, v_f32_2 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_f32_2::PackedType));
  }

  void store(const v_f32_2 &src, v_f32_2::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_f32_2::PackedType));
  }

  void store(const v_f32_2 &src, v_f32_2::ValueType *const dst) noexcept {
    _mm_store_sd(reinterpret_cast<double *>(dst), _mm_castps_pd(src.components));
  }
}
