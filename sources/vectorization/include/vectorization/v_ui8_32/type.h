#pragma once

#include "vectorization/v_ui8_16/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_ui8_32 {
    static constexpr ASizeT SIZE = VectorSizes::X32;
    static constexpr ASizeT HALF_SIZE = VectorSizes::X16;
    using ValueType = UInt_8;
    using BoolType = ValueType;
    using VectorType = v_ui8_32;
    using HalfVectorType = v_ui8_16;
    using VectorBoolType = VectorType;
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

    v_ui8_32() noexcept;
    explicit(false) v_ui8_32(const PackedType &vector) noexcept;
    // Broadcasts the half into both halves, so that v[i] == v[i + HALF_SIZE]
    explicit v_ui8_32(const HalfPackedType &half_to_broadcast) noexcept;
    explicit v_ui8_32(const HalfVectorType &half_to_broadcast) noexcept;
    // The lanes x1 to x16 from lower, x17 to x32 from upper
    explicit v_ui8_32(const HalfVectorType &lower, const HalfVectorType &upper) noexcept;
    explicit v_ui8_32(ValueType scalar) noexcept;
    explicit v_ui8_32(
        ValueType x1, ValueType x2, ValueType x3, ValueType x4, ValueType x5, ValueType x6, ValueType x7, ValueType x8,
        ValueType x9, ValueType x10, ValueType x11, ValueType x12, ValueType x13, ValueType x14, ValueType x15,
        ValueType x16, ValueType x17, ValueType x18, ValueType x19, ValueType x20, ValueType x21, ValueType x22,
        ValueType x23, ValueType x24, ValueType x25, ValueType x26, ValueType x27, ValueType x28, ValueType x29,
        ValueType x30, ValueType x31, ValueType x32
    ) noexcept;

    /// @brief Constructs from a 32-byte aligned array.
    explicit v_ui8_32(const ValueType *values) noexcept;

    v_ui8_32 &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui8_32 &src, v_ui8_32 *dst) noexcept;

  void store(const v_ui8_32 &src, v_ui8_32::PackedType *dst) noexcept;

  // dst has to be aligned to 32 bytes
  void store(const v_ui8_32 &src, v_ui8_32::ValueType *dst) noexcept;
}
