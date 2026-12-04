#pragma once

#include "vectorization/v_f64_4/type.h"
#include "vectorization/v_i64_3/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Three float64 components in the register(s) of a v_f64_4: v_f32_3 in double precision. The fourth lane is
  // unspecified: constructors and operations may leave anything there (also NaN or infinity), no operation lets it
  // influence a result, and nothing may rely on it.
  struct [[nodiscard]] v_f64_3 {
    static constexpr ASizeT SIZE = VectorSizes::Z;
    using ValueType = Float_64;
    using BoolType = v_i64_3::BoolType;
    using VectorType = v_f64_3;
    // Three lanes, like the vector: allTrue, anyTrue, allFalse and anyFalse test x, y and z
    using VectorBoolType = v_i64_3;
    using PackedType = v_f64_4::PackedType;

    PackedType components;

    v_f64_3() noexcept;
    explicit(false) v_f64_3(const PackedType &vector) noexcept;
    explicit v_f64_3(ValueType scalar) noexcept;
    explicit v_f64_3(ValueType x, ValueType y) noexcept;
    explicit v_f64_3(ValueType x, ValueType y, ValueType z) noexcept;
    explicit v_f64_3(const PackedType *vector) noexcept;
    explicit v_f64_3(const VectorType *vector) noexcept;

    /// @brief Constructs from an array of three doubles: reads exactly three, and needs no alignment.
    explicit v_f64_3(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_f64_3 &src, v_f64_3 *dst) noexcept;

  void store(const v_f64_3 &src, v_f64_3::PackedType *dst) noexcept;

  // Writes exactly three doubles; dst needs no alignment.
  void store(const v_f64_3 &src, v_f64_3::ValueType *dst) noexcept;
}
