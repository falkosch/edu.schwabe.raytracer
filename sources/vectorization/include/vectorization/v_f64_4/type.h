#pragma once

#include "vectorization/v_i64_4/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_f64_4 {
    static constexpr ASizeT SIZE = VectorSizes::W;
    static constexpr ASizeT HALF_SIZE = VectorSizes::Y;
    using ValueType = Float_64;
    using BoolType = v_i64_4::ValueType;
    using VectorType = v_f64_4;
    using VectorBoolType = v_i64_4;
    using HalfPackedType = PackedTypes<ValueType, HALF_SIZE>::Type;

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    using PackedType = PackedTypes<ValueType, SIZE>::Type;
#else
    struct PackedType {
      HalfPackedType lo;
      HalfPackedType hi;
    };
#endif

    PackedType components;

    v_f64_4() noexcept;
    explicit(false) v_f64_4(const PackedType &vector) noexcept;
    explicit v_f64_4(ValueType scalar) noexcept;
    // The lanes not given are 0.
    explicit v_f64_4(ValueType x, ValueType y) noexcept;
    explicit v_f64_4(ValueType x, ValueType y, ValueType z) noexcept;
    explicit v_f64_4(ValueType x, ValueType y, ValueType z, ValueType w) noexcept;
    explicit v_f64_4(const PackedType *vector) noexcept;
    explicit v_f64_4(const VectorType *vector) noexcept;
    explicit v_f64_4(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_f64_4 &src, v_f64_4 *dst) noexcept;

  void store(const v_f64_4 &src, v_f64_4::PackedType *dst) noexcept;

  void store(const v_f64_4 &src, v_f64_4::ValueType *dst) noexcept;
}
