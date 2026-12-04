#include "vectorization/v_ui32_2/type.h"

#include "vectorization/v_ui32_4/constants.h"

#include <cassert>
#include <cstring>

namespace vectorization {
  v_ui32_2::v_ui32_2() noexcept : components(Zero<v_ui32_4>().components) {
  }

  v_ui32_2::v_ui32_2(const PackedType &vector) noexcept : components(vector) {
  }

  v_ui32_2::v_ui32_2(const ValueType scalar) noexcept : components(v_ui32_4(scalar).components) {
  }

  v_ui32_2::v_ui32_2(const ValueType x, const ValueType y) noexcept : components(v_ui32_4(x, y).components) {
  }

  v_ui32_2::v_ui32_2(const PackedType *const vector) noexcept : components() {
    std::memcpy(&this->components, vector, sizeof(PackedType));
  }

  v_ui32_2::v_ui32_2(const VectorType *const vector) noexcept : components() {
    std::memcpy(&this->components, &vector->components, sizeof(PackedType));
  }

  // x and y as one 64-bit load: nothing past the second integer is read
  v_ui32_2::v_ui32_2(const ValueType *const values) noexcept
      : components(_mm_loadl_epi64(reinterpret_cast<const PackedInts_128 *>(values))) {
  }

  v_ui32_2 &v_ui32_2::operator=(const PackedType &vector) noexcept {
    components = vector;
    return *this;
  }

  v_ui32_2::ValueType &v_ui32_2::operator[](const int index) noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_ui32_2::ValueType &v_ui32_2::operator[](const int index) const noexcept {
    assert(static_cast<int>(VectorIndices::X) <= index && static_cast<ASizeT>(index) < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  v_ui32_2::ValueType &v_ui32_2::operator[](const ASizeT index) noexcept {
    assert(index < SIZE);
    return reinterpret_cast<ValueType *const>(this)[index];
  }

  const v_ui32_2::ValueType &v_ui32_2::operator[](const ASizeT index) const noexcept {
    assert(index < SIZE);
    return reinterpret_cast<const ValueType *const>(this)[index];
  }

  void store(const v_ui32_2 &src, v_ui32_2 *const dst) noexcept {
    std::memcpy(&dst->components, &src.components, sizeof(v_ui32_2::PackedType));
  }

  void store(const v_ui32_2 &src, v_ui32_2::PackedType *const dst) noexcept {
    std::memcpy(dst, &src.components, sizeof(v_ui32_2::PackedType));
  }

  void store(const v_ui32_2 &src, v_ui32_2::ValueType *const dst) noexcept {
    _mm_storel_epi64(reinterpret_cast<PackedInts_128 *>(dst), src.components);
  }
}
