#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_ui8_16 {
    static constexpr ASizeT SIZE = VectorSizes::X16;
    using ValueType = UInt_8;
    using BoolType = ValueType;
    using VectorType = v_ui8_16;
    using VectorBoolType = VectorType;
    using PackedType = PackedTypes<ValueType, SIZE>::Type;

    PackedType components;

    v_ui8_16() noexcept;
    explicit(false) v_ui8_16(const PackedType &vector) noexcept;
    explicit v_ui8_16(ValueType scalar) noexcept;
    explicit v_ui8_16(
        ValueType x1, ValueType x2, ValueType x3, ValueType x4, ValueType x5, ValueType x6, ValueType x7, ValueType x8,
        ValueType x9, ValueType x10, ValueType x11, ValueType x12, ValueType x13, ValueType x14, ValueType x15,
        ValueType x16
    ) noexcept;

    /// @brief Constructs from a 16-byte aligned array.
    explicit v_ui8_16(const ValueType *values) noexcept;

    v_ui8_16 &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui8_16 &src, v_ui8_16 *dst) noexcept;

  void store(const v_ui8_16 &src, v_ui8_16::PackedType *dst) noexcept;

  // dst has to be aligned to 16 bytes
  void store(const v_ui8_16 &src, v_ui8_16::ValueType *dst) noexcept;
}
