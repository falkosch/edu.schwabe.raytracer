#pragma once

#include "api.h"

#include "vectorization/v_f64_4/type.h"
#include "vectorization/v_f64_8/type.h"

#include "vectorization/architecture.h"

namespace vectorization {
  // Structure of arrays containing eight v_f64_4, one per lane:
  // this->soaX = x1, x2, x3, x4, x5, x6, x7, x8
  // this->soaY = y1, y2, y3, y4, y5, y6, y7, y8
  // this->soaZ = z1, z2, z3, z4, z5, z6, z7, z8
  // this->soaW = w1, w2, w3, w4, w5, w6, w7, w8
  struct v_f64_4x8 {
    using SOAVectorType = v_f64_8;
    using AOSVectorType = v_f64_4;
    using PackedType = SOAVectorType::PackedType;
    using ValueType = SOAVectorType::ValueType;
    using BoolType = BoolTypes<ValueType>::Type;
    // a mask per lane, as the soa vector type's comparisons give it
    using VectorBoolType = SOAVectorType::VectorBoolType;

    static constexpr ASizeT SIZE_SOA = SOAVectorType::SIZE;
    static constexpr ASizeT SIZE_AOS = AOSVectorType::SIZE;
    static constexpr ASizeT SIZE = SIZE_SOA * SIZE_AOS;

    SOAVectorType soaX, soaY, soaZ, soaW;

    v_f64_4x8() noexcept;
    explicit v_f64_4x8(
        const PackedType &soaXIn, const PackedType &soaYIn, const PackedType &soaZIn, const PackedType &soaWIn
    ) noexcept;
    explicit v_f64_4x8(
        const SOAVectorType &soaXIn, const SOAVectorType &soaYIn, const SOAVectorType &soaZIn,
        const SOAVectorType &soaWIn
    ) noexcept;
    // broadcasting aos vector into its soa vectors
    explicit v_f64_4x8(const AOSVectorType &aos) noexcept;
    // SIZE_SOA aos vectors, vectors[i] into lane i
    explicit v_f64_4x8(const AOSVectorType *vectors) noexcept;
    // SIZE values in soa order (the x of all lanes, then the y, the z, the w), aligned like the soa vector type
    explicit v_f64_4x8(const ValueType *values) noexcept;
  };

  // Stores the lanes as SIZE_SOA aos vectors, lane i into dst[i]
  void store(const v_f64_4x8 &src, v_f64_4x8::AOSVectorType *dst) noexcept;
}
