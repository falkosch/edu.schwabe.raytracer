#include "vectorization/v_i64_4/constants.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  v_i64_4 Zero<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_i64_4::PackedType>();
#else
    return {{Zero<v_i64_4::HalfPackedType>(), Zero<v_i64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_i64_4 One<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{1}>();
#else
    return v_i64_4(Int_64{1});
#endif
  }

  template <>
  v_i64_4 NegativeOne<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{-1}>();
#else
    return v_i64_4(Int_64{-1});
#endif
  }
  template <>
  v_i64_4 MaskAll<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}>();
#else
    return v_i64_4(~Int_64{0}, ~Int_64{0}, ~Int_64{0}, ~Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskX<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, true, false, false, false>();
#else
    return v_i64_4(~Int_64{0}, Int_64{0}, Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskXY<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, true, true, false, false>();
#else
    return v_i64_4(~Int_64{0}, ~Int_64{0}, Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskXYZ<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, true, true, true, false>();
#else
    return v_i64_4(~Int_64{0}, ~Int_64{0}, ~Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskXYZW<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}>();
#else
    return v_i64_4(~Int_64{0}, ~Int_64{0}, ~Int_64{0}, ~Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskY<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, true, false, false>();
#else
    return v_i64_4(Int_64{0}, ~Int_64{0}, Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskYZ<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, true, true, false>();
#else
    return v_i64_4(Int_64{0}, ~Int_64{0}, ~Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskYZW<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, true, true, true>();
#else
    return v_i64_4(Int_64{0}, ~Int_64{0}, ~Int_64{0}, ~Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskZ<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, false, true, false>();
#else
    return v_i64_4(Int_64{0}, Int_64{0}, ~Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskZW<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, false, true, true>();
#else
    return v_i64_4(Int_64{0}, Int_64{0}, ~Int_64{0}, ~Int_64{0});
#endif
  }

  template <>
  v_i64_4 MaskW<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, ~UInt_64{0}, false, false, false, true>();
#else
    return v_i64_4(Int_64{0}, Int_64{0}, Int_64{0}, ~Int_64{0});
#endif
  }

  template <>
  v_i64_4 OneX<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{1}, true, false, false, false>();
#else
    return v_i64_4(Int_64{1}, Int_64{0}, Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 OneY<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{1}, false, true, false, false>();
#else
    return v_i64_4(Int_64{0}, Int_64{1}, Int_64{0}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 OneZ<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{1}, false, false, true, false>();
#else
    return v_i64_4(Int_64{0}, Int_64{0}, Int_64{1}, Int_64{0});
#endif
  }

  template <>
  v_i64_4 OneW<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{1}, false, false, false, true>();
#else
    return v_i64_4(Int_64{0}, Int_64{0}, Int_64{0}, Int_64{1});
#endif
  }

  template <>
  v_i64_4 Two<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{2}>();
#else
    return v_i64_4(Int_64{2});
#endif
  }

  template <>
  v_i64_4 NegativeTwo<v_i64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_i64_4::PackedType, Int_64{-2}>();
#else
    return v_i64_4(Int_64{-2});
#endif
  }
}
