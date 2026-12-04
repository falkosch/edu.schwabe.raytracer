#include "vectorization/v_ui64_3/type.h"

#include "vectorization/v_ui64_4/constants.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_ui64_3::v_ui64_3() noexcept : components(Zero<v_ui64_4>().components) {
  }

  v_ui64_3::v_ui64_3(const PackedType &vector) noexcept : components(vector) {
  }

  v_ui64_3::v_ui64_3(const ValueType scalar) noexcept : components(v_ui64_4(scalar).components) {
  }

  v_ui64_3::v_ui64_3(const ValueType x, const ValueType y) noexcept : components(v_ui64_4(x, y).components) {
  }

  v_ui64_3::v_ui64_3(const ValueType x, const ValueType y, const ValueType z) noexcept
      : components(v_ui64_4(x, y, z).components) {
  }

  v_ui64_3::v_ui64_3(const PackedType *const vector) noexcept : components() {
    std::memcpy(&this->components, vector, sizeof(PackedType));
  }

  v_ui64_3::v_ui64_3(const VectorType *const vector) noexcept : components() {
    std::memcpy(&this->components, &vector->components, sizeof(PackedType));
  }

  v_ui64_3::v_ui64_3(const ValueType *const values) noexcept
  // x and y as one 128-bit load, z as a 64-bit load: nothing past the third integer is read
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      : components(_mm256_insertf128_si256(
            _mm256_castsi128_si256(_mm_loadu_si128(reinterpret_cast<const PackedInts_128 *>(values))),
            _mm_loadl_epi64(reinterpret_cast<const PackedInts_128 *>(values + VectorIndices::Z)), 1
        )) {
#else
      : components{
            _mm_loadu_si128(reinterpret_cast<const PackedInts_128 *>(values)),
            _mm_loadl_epi64(reinterpret_cast<const PackedInts_128 *>(values + VectorIndices::Z))
        } {
#endif
  }

  v_ui64_3 &v_ui64_3::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_ui64_3::ValueType &v_ui64_3::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_ui64_3::ValueType &v_ui64_3::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  v_ui64_3::ValueType &v_ui64_3::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_ui64_3::ValueType &v_ui64_3::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  void store(const v_ui64_3 &src, v_ui64_3 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_ui64_3::PackedType));
  }

  void store(const v_ui64_3 &src, v_ui64_3::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_ui64_3::PackedType));
  }

  void store(const v_ui64_3 &src, v_ui64_3::ValueType *const dst) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    _mm_storeu_si128(reinterpret_cast<PackedInts_128 *>(dst), _mm256_castsi256_si128(src.components));
    _mm_storel_epi64(
        reinterpret_cast<PackedInts_128 *>(dst + VectorIndices::Z), _mm256_extractf128_si256(src.components, 1)
    );
#else
    _mm_storeu_si128(reinterpret_cast<PackedInts_128 *>(dst), src.components.lo);
    _mm_storel_epi64(reinterpret_cast<PackedInts_128 *>(dst + VectorIndices::Z), src.components.hi);
#endif
  }
}
