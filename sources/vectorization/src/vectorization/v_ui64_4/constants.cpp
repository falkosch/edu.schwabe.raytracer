#include "vectorization/v_ui64_4/constants.h"

#include "vectorization/constants/packed_constant.h"

namespace vectorization {
  template <>
  v_ui64_4 Zero<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return Zero<v_ui64_4::PackedType>();
#else
    return {{Zero<v_ui64_4::HalfPackedType>(), Zero<v_ui64_4::HalfPackedType>()}};
#endif
  }

  template <>
  v_ui64_4 One<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{1}>();
#else
    return v_ui64_4(UInt_64{1});
#endif
  }
  template <>
  v_ui64_4 MaskAll<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}>();
#else
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskX<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, true, false, false, false>();
#else
    return v_ui64_4(~UInt_64{0}, UInt_64{0}, UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskXY<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, true, true, false, false>();
#else
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskXYZ<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, true, true, true, false>();
#else
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskXYZW<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}>();
#else
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskY<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, true, false, false>();
#else
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskYZ<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, true, true, false>();
#else
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskYZW<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, true, true, true>();
#else
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskZ<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, false, true, false>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{0}, ~UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskZW<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, false, true, true>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 MaskW<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, ~UInt_64{0}, false, false, false, true>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{0}, ~UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 OneX<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{1}, true, false, false, false>();
#else
    return v_ui64_4(UInt_64{1}, UInt_64{0}, UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 OneY<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{1}, false, true, false, false>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{1}, UInt_64{0}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 OneZ<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{1}, false, false, true, false>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{1}, UInt_64{0});
#endif
  }

  template <>
  v_ui64_4 OneW<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{1}, false, false, false, true>();
#else
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{0}, UInt_64{1});
#endif
  }

  template <>
  v_ui64_4 Two<v_ui64_4>() noexcept {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    return packedConstant<v_ui64_4::PackedType, UInt_64{2}>();
#else
    return v_ui64_4(UInt_64{2});
#endif
  }
}
