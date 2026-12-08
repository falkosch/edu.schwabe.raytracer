#pragma once

#include "vectorization/v_f64_4/type.h"
#include "vectorization/v_i64_8/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Two v_f64_4, as AVX-512 isn't targeted: v_f32_8's counterpart in double precision
  struct [[nodiscard]] v_f64_8 {
    static constexpr ASizeT SIZE = VectorSizes::X8;
    static constexpr ASizeT HALF_SIZE = VectorSizes::W;
    using ValueType = Float_64;
    using BoolType = v_i64_8::ValueType;
    using VectorType = v_f64_8;
    using HalfVectorType = v_f64_4;
    using VectorBoolType = v_i64_8;
    using HalfPackedType = HalfVectorType::PackedType;

    struct PackedType {
      HalfPackedType lo;
      HalfPackedType hi;
    };

    PackedType components;

    v_f64_8() noexcept;
    // The lanes hold anything: for blocks that are written before they are read
    explicit v_f64_8(Uninitialized uninitialized) noexcept;
    explicit(false) v_f64_8(const PackedType &vector) noexcept;
    // Broadcasts the half to both halves, so that v[i] == v[i + HALF_SIZE].
    explicit v_f64_8(const HalfPackedType &half_to_broadcast) noexcept;
    explicit v_f64_8(const HalfVectorType &half_to_broadcast) noexcept;
    // The lanes x1 to x4 from lower, x5 to x8 from upper
    explicit v_f64_8(const HalfVectorType &lower, const HalfVectorType &upper) noexcept;
    explicit v_f64_8(ValueType scalar) noexcept;
    // The lanes x5 to x8 are 0.
    explicit v_f64_8(ValueType x1, ValueType x2, ValueType x3, ValueType x4) noexcept;
    explicit v_f64_8(
        ValueType x1, ValueType x2, ValueType x3, ValueType x4, ValueType x5, ValueType x6, ValueType x7, ValueType x8
    ) noexcept;
    explicit v_f64_8(const ValueType *values) noexcept;

    VectorType &operator=(const PackedType &vector) noexcept;

    [[nodiscard]] ValueType &operator[](int index) noexcept;
    [[nodiscard]] const ValueType &operator[](int index) const noexcept;
    [[nodiscard]] ValueType &operator[](ASizeT index) noexcept;
    [[nodiscard]] const ValueType &operator[](ASizeT index) const noexcept;
  };

  void store(const v_f64_8 &src, v_f64_8 *dst) noexcept;

  void store(const v_f64_8 &src, v_f64_8::PackedType *dst) noexcept;

  void store(const v_f64_8 &src, v_f64_8::ValueType *dst) noexcept;
}
