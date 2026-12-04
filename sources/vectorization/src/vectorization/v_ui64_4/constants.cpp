#include "vectorization/v_ui64_4/constants.h"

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
    return _mm256_set1_epi64x(1);
#else
    return {{_mm_set1_epi64x(1), _mm_set1_epi64x(1)}};
#endif
  }
  template <>
  v_ui64_4 MaskAll<v_ui64_4>() noexcept {
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
  }

  template <>
  v_ui64_4 MaskX<v_ui64_4>() noexcept {
    return v_ui64_4(~UInt_64{0}, UInt_64{0}, UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskXY<v_ui64_4>() noexcept {
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskXYZ<v_ui64_4>() noexcept {
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskXYZW<v_ui64_4>() noexcept {
    return v_ui64_4(~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
  }

  template <>
  v_ui64_4 MaskY<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskYZ<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskYZW<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, ~UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
  }

  template <>
  v_ui64_4 MaskZ<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{0}, ~UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 MaskZW<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{0}, ~UInt_64{0}, ~UInt_64{0});
  }

  template <>
  v_ui64_4 MaskW<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{0}, ~UInt_64{0});
  }

  template <>
  v_ui64_4 OneX<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{1}, UInt_64{0}, UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 OneY<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{1}, UInt_64{0}, UInt_64{0});
  }

  template <>
  v_ui64_4 OneZ<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{1}, UInt_64{0});
  }

  template <>
  v_ui64_4 OneW<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{0}, UInt_64{0}, UInt_64{0}, UInt_64{1});
  }

  template <>
  v_ui64_4 Two<v_ui64_4>() noexcept {
    return v_ui64_4(UInt_64{2});
  }
}
