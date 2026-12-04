#pragma once

#include "vectorization/v_i32_4/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Two int32 components in one SSE register, the integer companion of v_f32_2. The upper two lanes are
  // unspecified: constructors and operations may leave anything there, no operation lets them influence a result, and
  // nothing may rely on them. It is the mask type of v_f32_2: comparisons return it, and its allTrue, anyTrue, allFalse
  // and anyFalse test the two lanes.
  struct [[nodiscard]] v_i32_2 {
    static constexpr ASizeT SIZE = VectorSizes::Y;
    using ValueType = Int_32;
    using BoolType = v_i32_4::BoolType;
    using VectorType = v_i32_2;
    using VectorBoolType = VectorType;
    using PackedType = v_i32_4::PackedType;

    PackedType components;

    v_i32_2() noexcept;
    explicit(false) v_i32_2(const PackedType &vector) noexcept;
    explicit v_i32_2(ValueType scalar) noexcept;
    explicit v_i32_2(ValueType x, ValueType y) noexcept;
    explicit v_i32_2(const PackedType *vector) noexcept;
    explicit v_i32_2(const VectorType *vector) noexcept;

    /// @brief Constructs from an array of two integers: reads exactly two, and needs no alignment.
    explicit v_i32_2(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_i32_2 &src, v_i32_2 *dst) noexcept;

  void store(const v_i32_2 &src, v_i32_2::PackedType *dst) noexcept;

  // Writes exactly two integers; dst needs no alignment.
  void store(const v_i32_2 &src, v_i32_2::ValueType *dst) noexcept;
}
