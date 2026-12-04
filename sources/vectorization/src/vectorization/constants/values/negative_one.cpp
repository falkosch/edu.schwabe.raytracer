#include "vectorization/constants/values/negative_one.h"

#include "vectorization/constants/values/negative_zero.h"
#include "vectorization/constants/values/one.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
  template <>
  Int_8 NegativeOne() noexcept {
    return Int_8{-1};
  }

  template <>
  Int_16 NegativeOne() noexcept {
    return Int_16{-1};
  }

  template <>
  Int_32 NegativeOne() noexcept {
    return Int_32{-1};
  }

  template <>
  Int_64 NegativeOne() noexcept {
    return Int_64{-1};
  }

  template <>
  PackedFloat2_128 NegativeOne<PackedFloat2_128>() noexcept {
    return _mm_or_pd(One<PackedFloat2_128>(), NegativeZero<PackedFloat2_128>());
  }

  template <>
  PackedFloat4_128 NegativeOne<PackedFloat4_128>() noexcept {
    return _mm_or_ps(One<PackedFloat4_128>(), NegativeZero<PackedFloat4_128>());
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  template <>
  PackedFloat4_256 NegativeOne<PackedFloat4_256>() noexcept {
    return _mm256_or_pd(One<PackedFloat4_256>(), NegativeZero<PackedFloat4_256>());
  }

  template <>
  PackedFloat8_256 NegativeOne<PackedFloat8_256>() noexcept {
    return _mm256_or_ps(One<PackedFloat8_256>(), NegativeZero<PackedFloat8_256>());
  }
#endif

  template <>
  Float_32 NegativeOne<Float_32>() noexcept {
    return x(NegativeOne<PackedFloat4_128>());
  }

  template <>
  Float_64 NegativeOne<Float_64>() noexcept {
    return x(NegativeOne<PackedFloat2_128>());
  }
}
