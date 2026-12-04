#pragma once

#include "vectorization/architecture.h"

namespace vectorization {
  struct [[nodiscard]] v_ui64_4 {
    static constexpr ASizeT SIZE = VectorSizes::W;
    static constexpr ASizeT HALF_SIZE = VectorSizes::Y;
    using ValueType = UInt_64;
    using BoolType = UInt_64;
    using VectorType = v_ui64_4;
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

    v_ui64_4() noexcept;
    explicit(false) v_ui64_4(const PackedType &vector) noexcept;
    explicit v_ui64_4(ValueType scalar) noexcept;
    // The lanes not given are 0.
    explicit v_ui64_4(ValueType x, ValueType y) noexcept;
    explicit v_ui64_4(ValueType x, ValueType y, ValueType z) noexcept;
    explicit v_ui64_4(ValueType x, ValueType y, ValueType z, ValueType w) noexcept;
    explicit v_ui64_4(const PackedType *vector) noexcept;
    explicit v_ui64_4(const VectorType *vector) noexcept;
    explicit v_ui64_4(const ValueType *values) noexcept;

    v_ui64_4 &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_ui64_4 &src, v_ui64_4 *dst) noexcept;

  void store(const v_ui64_4 &src, v_ui64_4::PackedType *dst) noexcept;

  void store(const v_ui64_4 &src, v_ui64_4::ValueType *dst) noexcept;
}
