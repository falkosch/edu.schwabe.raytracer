#include "vectorization/v_f64_4/accessors.h"

#include "vectorization/accessors/component_256d.h"
#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/replace_component_256d.h"
#include "vectorization/accessors/replace_component_128d.h"

#include "vectorization/v_f64_4/blends.h"

#include "vectorization/v_i64_4/operators.h"

#include <cassert>

namespace vectorization {
  template <>
  v_f64_4::ValueType component<VectorIndices::X>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return component<VectorIndices::X>(v.components);
#else
    return component<VectorIndices::X>(v.components.lo);
#endif
  }

  template <>
  v_f64_4::ValueType component<VectorIndices::Y>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return component<VectorIndices::Y>(v.components);
#else
    return component<VectorIndices::Y>(v.components.lo);
#endif
  }

  template <>
  v_f64_4::ValueType component<VectorIndices::Z>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return component<VectorIndices::Z>(v.components);
#else
    return component<VectorIndices::X>(v.components.hi);
#endif
  }

  template <>
  v_f64_4::ValueType component<VectorIndices::W>(const v_f64_4 &v) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return component<VectorIndices::W>(v.components);
#else
    return component<VectorIndices::Y>(v.components.hi);
#endif
  }

  v_f64_4::ValueType x(const v_f64_4 &v) noexcept { return component<VectorIndices::X>(v); }
  v_f64_4::ValueType y(const v_f64_4 &v) noexcept { return component<VectorIndices::Y>(v); }
  v_f64_4::ValueType z(const v_f64_4 &v) noexcept { return component<VectorIndices::Z>(v); }
  v_f64_4::ValueType w(const v_f64_4 &v) noexcept { return component<VectorIndices::W>(v); }

  template <>
  v_f64_4 replaceComponent<VectorIndices::X>(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent<VectorIndices::X>(v.components, s);
#else
    return {{replaceComponent<VectorIndices::X>(v.components.lo, s), v.components.hi}};
#endif
  }

  template <>
  v_f64_4 replaceComponent<VectorIndices::Y>(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent<VectorIndices::Y>(v.components, s);
#else
    return {{replaceComponent<VectorIndices::Y>(v.components.lo, s), v.components.hi}};
#endif
  }

  template <>
  v_f64_4 replaceComponent<VectorIndices::Z>(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent<VectorIndices::Z>(v.components, s);
#else
    return {{v.components.lo, replaceComponent<VectorIndices::X>(v.components.hi, s)}};
#endif
  }

  template <>
  v_f64_4 replaceComponent<VectorIndices::W>(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return replaceComponent<VectorIndices::W>(v.components, s);
#else
    return {{v.components.lo, replaceComponent<VectorIndices::Y>(v.components.hi, s)}};
#endif
  }

  v_f64_4 replaceX(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept { return replaceComponent<VectorIndices::X>(v, s); }
  v_f64_4 replaceY(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept { return replaceComponent<VectorIndices::Y>(v, s); }
  v_f64_4 replaceZ(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept { return replaceComponent<VectorIndices::Z>(v, s); }
  v_f64_4 replaceW(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept { return replaceComponent<VectorIndices::W>(v, s); }

  v_f64_4::ValueType x1(const v_f64_4 &v) noexcept {
    return x(v);
  }

  v_f64_4::ValueType x2(const v_f64_4 &v) noexcept {
    return y(v);
  }

  v_f64_4::ValueType x3(const v_f64_4 &v) noexcept {
    return z(v);
  }

  v_f64_4::ValueType x4(const v_f64_4 &v) noexcept {
    return w(v);
  }

  v_f64_4 replaceX1(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
    return replaceX(v, s);
  }

  v_f64_4 replaceX2(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
    return replaceY(v, s);
  }

  v_f64_4 replaceX3(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
    return replaceZ(v, s);
  }

  v_f64_4 replaceX4(const v_f64_4 &v, const v_f64_4::ValueType s) noexcept {
    return replaceW(v, s);
  }

  v_f64_4 replaceComponent(const v_f64_4 &v, const v_f64_4 &replacement, const ASizeT index) noexcept {
    assert(index < v_f64_4::SIZE);
    const auto lanes = v_i64_4(Int_64{0}, Int_64{1}, Int_64{2}, Int_64{3});
    return blendMasked(v, replacement, lanes == v_i64_4(static_cast<Int_64>(index)));
  }

  v_f64_4 replaceComponent(const v_f64_4 &v, const v_f64_4::ValueType replacement, const ASizeT index) noexcept {
    return replaceComponent(v, v_f64_4(replacement), index);
  }
}
