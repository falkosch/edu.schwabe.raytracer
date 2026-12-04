#pragma once

#include "vectorization/v_i32_2/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Two float32 components in one SSE register. The upper two lanes of the register are unspecified: constructors and
  // operations may leave anything there (also NaN or infinity), no operation lets them influence a result, and nothing
  // may rely on them.
  struct [[nodiscard]] v_f32_2 {
    static constexpr ASizeT SIZE = VectorSizes::Y;
    using ValueType = Float_32;
    using BoolType = v_i32_2::BoolType;
    using VectorType = v_f32_2;
    // Two lanes, like the vector: allTrue, anyTrue, allFalse and anyFalse test x and y
    using VectorBoolType = v_i32_2;
    using PackedType = PackedTypes<ValueType, VectorSizes::W>::Type;

    PackedType components;

    v_f32_2() noexcept;
    explicit(false) v_f32_2(const PackedType &vector) noexcept;
    explicit v_f32_2(ValueType scalar) noexcept;
    explicit v_f32_2(ValueType x, ValueType y) noexcept;
    explicit v_f32_2(const PackedType *vector) noexcept;
    explicit v_f32_2(const VectorType *vector) noexcept;

    /// @brief Constructs from an array of two floats: reads exactly two, and needs no alignment.
    explicit v_f32_2(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_f32_2 &src, v_f32_2 *dst) noexcept;

  void store(const v_f32_2 &src, v_f32_2::PackedType *dst) noexcept;

  // Writes exactly two floats; dst needs no alignment.
  void store(const v_f32_2 &src, v_f32_2::ValueType *dst) noexcept;
}
