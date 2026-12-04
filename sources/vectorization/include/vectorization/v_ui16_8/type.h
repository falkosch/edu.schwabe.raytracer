#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_ui16_8 {
    static constexpr ASizeT SIZE = VectorSizes::X8;
    using ValueType = UInt_16;
    using BoolType = ValueType;
    using VectorType = v_ui16_8;
    using VectorBoolType = VectorType;
    using PackedType = PackedTypes<ValueType, SIZE>::Type;

    PackedType components;

    v_ui16_8() noexcept;
    explicit(false) v_ui16_8(const PackedType &vector) noexcept;
    explicit v_ui16_8(ValueType scalar) noexcept;
    explicit v_ui16_8(
        ValueType x1, ValueType x2, ValueType x3, ValueType x4, ValueType x5, ValueType x6, ValueType x7, ValueType x8
    ) noexcept;

    /// @brief Constructs from a 16-byte aligned array.
    explicit v_ui16_8(const ValueType *values) noexcept;

    v_ui16_8 &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui16_8 &src, v_ui16_8 *dst) noexcept;

  void store(const v_ui16_8 &src, v_ui16_8::PackedType *dst) noexcept;

  // dst has to be aligned to 16 bytes
  void store(const v_ui16_8 &src, v_ui16_8::ValueType *dst) noexcept;
}
