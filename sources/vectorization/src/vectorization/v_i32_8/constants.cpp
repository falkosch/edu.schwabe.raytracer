#include "vectorization/v_i32_8.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  v_i32_8 Zero<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<PackedInts_256>();
#else
    const auto z = Zero<v_i32_8::HalfPackedType>();
    return {{z, z}};
#endif
  }

  template <>
  v_i32_8 One<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{1}>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{1}>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 Two<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{2}>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{2}>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 NegativeOne<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{-1}>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{-1}>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 NegativeTwo<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{-2}>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{-2}>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 OneX<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{1}, true, false, false, false>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{1}, true, false, false, false>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 OneY<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{1}, false, true, false, false>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{1}, false, true, false, false>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 OneZ<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{1}, false, false, true, false>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{1}, false, false, true, false>();
    return {{half, half}};
#endif
  }

  template <>
  v_i32_8 OneW<v_i32_8>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<PackedInts_256, Int_32{1}, false, false, false, true>();
#else
    const auto half = packedConstant<v_i32_8::HalfPackedType, Int_32{1}, false, false, false, true>();
    return {{half, half}};
#endif
  }
}
