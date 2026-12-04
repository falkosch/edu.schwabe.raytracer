#pragma once

#include "vectorization/v_ui32_4/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Three unsigned int32 components in one SSE register, the integer companion of v_f32_3. The fourth lane is
  // unspecified: constructors and operations may leave anything there, no operation lets it influence a result, and
  // nothing may rely on it. Its comparisons return it as their mask, like v_ui32_4's.
  struct [[nodiscard]] v_ui32_3 {
    static constexpr ASizeT SIZE = VectorSizes::Z;
    using ValueType = UInt_32;
    using BoolType = v_ui32_4::BoolType;
    using VectorType = v_ui32_3;
    using VectorBoolType = VectorType;
    using PackedType = v_ui32_4::PackedType;

    PackedType components;

    v_ui32_3() noexcept;
    explicit(false) v_ui32_3(const PackedType &vector) noexcept;
    explicit v_ui32_3(ValueType scalar) noexcept;
    explicit v_ui32_3(ValueType x, ValueType y) noexcept;
    explicit v_ui32_3(ValueType x, ValueType y, ValueType z) noexcept;
    explicit v_ui32_3(const PackedType *vector) noexcept;
    explicit v_ui32_3(const VectorType *vector) noexcept;

    /// @brief Constructs from an array of three integers: reads exactly three, and needs no alignment.
    explicit v_ui32_3(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui32_3 &src, v_ui32_3 *dst) noexcept;

  void store(const v_ui32_3 &src, v_ui32_3::PackedType *dst) noexcept;

  // Writes exactly three integers; dst needs no alignment.
  void store(const v_ui32_3 &src, v_ui32_3::ValueType *dst) noexcept;
}
