#pragma once

#include "vectorization/v_ui16_8/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_ui16_16 {
    static constexpr ASizeT SIZE = VectorSizes::X16;
    static constexpr ASizeT HALF_SIZE = VectorSizes::X8;
    using ValueType = UInt_16;
    using BoolType = ValueType;
    using VectorType = v_ui16_16;
    using HalfVectorType = v_ui16_8;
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

    v_ui16_16() noexcept;
    explicit(false) v_ui16_16(const PackedType &vector) noexcept;
    // Broadcasts the half into both halves, so that v[i] == v[i + HALF_SIZE]
    explicit v_ui16_16(const HalfPackedType &half_to_broadcast) noexcept;
    explicit v_ui16_16(const HalfVectorType &half_to_broadcast) noexcept;
    // The lanes x1 to x8 from lower, x9 to x16 from upper
    explicit v_ui16_16(const HalfVectorType &lower, const HalfVectorType &upper) noexcept;
    explicit v_ui16_16(ValueType scalar) noexcept;
    explicit v_ui16_16(
        ValueType x1, ValueType x2, ValueType x3, ValueType x4, ValueType x5, ValueType x6, ValueType x7, ValueType x8,
        ValueType x9, ValueType x10, ValueType x11, ValueType x12, ValueType x13, ValueType x14, ValueType x15,
        ValueType x16
    ) noexcept;

    /// @brief Constructs from a 32-byte aligned array.
    explicit v_ui16_16(const ValueType *values) noexcept;

    v_ui16_16 &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui16_16 &src, v_ui16_16 *dst) noexcept;

  void store(const v_ui16_16 &src, v_ui16_16::PackedType *dst) noexcept;

  // dst has to be aligned to 32 bytes
  void store(const v_ui16_16 &src, v_ui16_16::ValueType *dst) noexcept;
}
