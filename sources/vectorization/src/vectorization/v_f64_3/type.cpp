#include "vectorization/v_f64_3/type.h"

#include "vectorization/v_f64_4/constants.h"

#include "vectorization/constants/values/zero.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_f64_3::v_f64_3() noexcept : components(Zero<v_f64_4>().components) {
  }

  v_f64_3::v_f64_3(const PackedType &vector) noexcept : components(vector) {
  }

  v_f64_3::v_f64_3(const ValueType scalar) noexcept : components(v_f64_4(scalar).components) {
  }

  v_f64_3::v_f64_3(const ValueType x, const ValueType y) noexcept : components(v_f64_4(x, y).components) {
  }

  v_f64_3::v_f64_3(const ValueType x, const ValueType y, const ValueType z) noexcept
      : components(v_f64_4(x, y, z).components) {
  }

  v_f64_3::v_f64_3(const PackedType *const vector) noexcept : components() {
    std::memcpy(&this->components, vector, sizeof(PackedType));
  }

  v_f64_3::v_f64_3(const VectorType *const vector) noexcept : components() {
    std::memcpy(&this->components, &vector->components, sizeof(PackedType));
  }

  v_f64_3::v_f64_3(const ValueType *const values) noexcept
  // x and y as one 128-bit load, z as a scalar load: nothing past the third double is read
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_insertf128_pd(
            _mm256_castpd128_pd256(_mm_loadu_pd(values)), _mm_load_sd(values + VectorIndices::Z), 1
        )) {
#else
      : components{_mm_loadu_pd(values), _mm_load_sd(values + VectorIndices::Z)} {
#endif
  }

  v_f64_3 &v_f64_3::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_f64_3::ValueType &v_f64_3::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f64_3::ValueType &v_f64_3::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  v_f64_3::ValueType &v_f64_3::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_f64_3::ValueType &v_f64_3::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  void store(const v_f64_3 &src, v_f64_3 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_f64_3::PackedType));
  }

  void store(const v_f64_3 &src, v_f64_3::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_f64_3::PackedType));
  }

  void store(const v_f64_3 &src, v_f64_3::ValueType *const dst) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    _mm_storeu_pd(dst, _mm256_castpd256_pd128(src.components));
    _mm_store_sd(dst + VectorIndices::Z, _mm256_extractf128_pd(src.components, 1));
#else
    _mm_storeu_pd(dst, src.components.lo);
    _mm_store_sd(dst + VectorIndices::Z, src.components.hi);
#endif
  }
}
