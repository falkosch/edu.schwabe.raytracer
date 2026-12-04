#pragma once

#include "vectorization/v_i64_4/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Three int64 components in the register(s) of a v_i64_4, the integer companion of v_f64_3. The fourth lane is
  // unspecified: constructors and operations may leave anything there, no operation lets it influence a result, and
  // nothing may rely on it. It is the mask type of v_f64_3: comparisons return it, and its allTrue, anyTrue,
  // allFalse and anyFalse test the three lanes.
  struct [[nodiscard]] v_i64_3 {
    static constexpr ASizeT SIZE = VectorSizes::Z;
    using ValueType = Int_64;
    using BoolType = v_i64_4::BoolType;
    using VectorType = v_i64_3;
    using VectorBoolType = VectorType;
    using PackedType = v_i64_4::PackedType;

    PackedType components;

    v_i64_3() noexcept;
    explicit(false) v_i64_3(const PackedType &vector) noexcept;
    explicit v_i64_3(ValueType scalar) noexcept;
    explicit v_i64_3(ValueType x, ValueType y) noexcept;
    explicit v_i64_3(ValueType x, ValueType y, ValueType z) noexcept;
    explicit v_i64_3(const PackedType *vector) noexcept;
    explicit v_i64_3(const VectorType *vector) noexcept;

    /// @brief Constructs from an array of three integers: reads exactly three, and needs no alignment.
    explicit v_i64_3(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_i64_3 &src, v_i64_3 *dst) noexcept;

  void store(const v_i64_3 &src, v_i64_3::PackedType *dst) noexcept;

  // Writes exactly three integers; dst needs no alignment.
  void store(const v_i64_3 &src, v_i64_3::ValueType *dst) noexcept;
}
