#include "vectorization/v_f32_3/type.h"

#include "vectorization/constants/values.h"
#include "vectorization/functions/broadcast.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_f32_3::v_f32_3() noexcept : components(Zero<PackedType>()) {
  }

  v_f32_3::v_f32_3(const PackedType &vector) noexcept : components(vector) {
  }

  v_f32_3::v_f32_3(const ValueType scalar) noexcept : components(broadcast(scalar)) {
  }

  v_f32_3::v_f32_3(const ValueType x, const ValueType y) noexcept
      : components(_mm_set_ps(Zero<ValueType>(), Zero<ValueType>(), y, x)) {
  }

  v_f32_3::v_f32_3(const ValueType x, const ValueType y, const ValueType z) noexcept
      : components(_mm_set_ps(Zero<ValueType>(), z, y, x)) {
  }

  v_f32_3::v_f32_3(const PackedType *const vector) noexcept : components() {
    std::memcpy(&this->components, vector, sizeof(PackedType));
  }

  v_f32_3::v_f32_3(const VectorType *const vector) noexcept : components() {
    std::memcpy(&this->components, &vector->components, sizeof(PackedType));
  }

  v_f32_3::v_f32_3(const ValueType *const values) noexcept
      // x and y as one 64-bit load, z as a scalar load: nothing past the third float is read
      : components(
            _mm_movelh_ps(
                _mm_castpd_ps(_mm_load_sd(reinterpret_cast<const double *>(values))),
                _mm_load_ss(values + VectorIndices::Z)
            )
        ) {
  }

  v_f32_3 &v_f32_3::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_f32_3::ValueType &v_f32_3::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f32_3::ValueType &v_f32_3::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  v_f32_3::ValueType &v_f32_3::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f32_3::ValueType &v_f32_3::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  void store(const v_f32_3 &src, v_f32_3 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_f32_3::PackedType));
  }

  void store(const v_f32_3 &src, v_f32_3::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_f32_3::PackedType));
  }

  void store(const v_f32_3 &src, v_f32_3::ValueType *const dst) noexcept {
    _mm_store_sd(reinterpret_cast<double *>(dst), _mm_castps_pd(src.components));
    _mm_store_ss(dst + VectorIndices::Z, _mm_movehl_ps(src.components, src.components));
  }
}
