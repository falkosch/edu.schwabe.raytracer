#include "vectorization/conversions/native.h"

#include "vectorization/constants/values.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"

namespace vectorization {
  template <>
  Int_8 convert<Int_8>(const Int_32 v) noexcept {
    return static_cast<Int_8>(v);
  }

  template <>
  UInt_8 convert<UInt_8>(const Int_32 v) noexcept {
    return static_cast<UInt_8>(v);
  }

  template <>
  Int_16 convert<Int_16>(const Int_32 v) noexcept {
    return static_cast<Int_16>(v);
  }

  template <>
  UInt_16 convert<UInt_16>(const Int_32 v) noexcept {
    return static_cast<UInt_16>(v);
  }

  template <>
  Int_32 convert<Int_32>(const Int_32 v) noexcept {
    return v;
  }

  template <>
  UInt_32 convert<UInt_32>(const Int_32 v) noexcept {
    return static_cast<UInt_32>(v);
  }

  template <>
  Int_64 convert<Int_64>(const Int_32 v) noexcept {
    return v;
  }

  template <>
  UInt_64 convert<UInt_64>(const Int_32 v) noexcept {
    return static_cast<UInt_64>(v);
  }

  template <>
  Float_32 convert<Float_32>(const Int_32 v) noexcept {
    return x(_mm_cvt_si2ss(Zero<PackedFloat4_128>(), v));
  }

  template <>
  Float_64 convert<Float_64>(const Int_32 v) noexcept {
    return x(_mm_cvtsi32_sd(Zero<PackedFloat2_128>(), v));
  }

  template <>
  Int_32 convert<Int_32>(const UInt_32 v) noexcept {
    return static_cast<Int_32>(v);
  }

  template <>
  Int_64 convert<Int_64>(const UInt_32 v) noexcept {
    return v;
  }

  template <>
  UInt_64 convert<UInt_64>(const UInt_32 v) noexcept {
    return v;
  }

  template <>
  Float_32 convert<Float_32>(const UInt_32 v) noexcept {
    return x(vectorization::_mm_cvtepu32_ps(_mm_set1_epi32(static_cast<Int_32>(v))));
  }

  template <>
  Float_64 convert<Float_64>(const UInt_32 v) noexcept {
    return v;
  }

  template <>
  Int_8 convert<Int_8>(const Int_64 v) noexcept {
    return static_cast<Int_8>(v);
  }

  template <>
  UInt_8 convert<UInt_8>(const Int_64 v) noexcept {
    return static_cast<UInt_8>(v);
  }

  template <>
  Int_16 convert<Int_16>(const Int_64 v) noexcept {
    return static_cast<Int_16>(v);
  }

  template <>
  UInt_16 convert<UInt_16>(const Int_64 v) noexcept {
    return static_cast<UInt_16>(v);
  }

  template <>
  Int_32 convert<Int_32>(const Int_64 v) noexcept {
    return static_cast<Int_32>(v);
  }

  template <>
  UInt_32 convert<UInt_32>(const Int_64 v) noexcept {
    return static_cast<UInt_32>(v);
  }

  template <>
  UInt_64 convert<UInt_64>(const Int_64 v) noexcept {
    return static_cast<UInt_64>(v);
  }

  template <>
  Float_32 convert<Float_32>(const Int_64 v) noexcept {
#ifdef ARCH_X64
    return x(_mm_cvtsi64_ss(Zero<PackedFloat4_128>(), v));
#else
    // let the compiler decide because "_mm_cvtsi64_ss" is not available on 32-bit x86
    return static_cast<Float_32>(v);
#endif
  }

  template <>
  Float_64 convert<Float_64>(const Int_64 v) noexcept {
#ifdef ARCH_X64
    return x(_mm_cvtsi64_sd(Zero<PackedFloat2_128>(), v));
#else
    // let the compiler decide because "_mm_cvtsi64_sd" is not available on 32-bit x86
    return static_cast<Float_64>(v);
#endif
  }

  template <>
  Int_32 convert<Int_32>(const UInt_64 v) noexcept {
    return static_cast<Int_32>(v);
  }

  template <>
  UInt_32 convert<UInt_32>(const UInt_64 v) noexcept {
    return static_cast<UInt_32>(v);
  }

  template <>
  Int_64 convert<Int_64>(const UInt_64 v) noexcept {
    return static_cast<Int_64>(v);
  }

  template <>
  Float_32 convert<Float_32>(const UInt_64 v) noexcept {
    return static_cast<Float_32>(v);
  }

  template <>
  Float_64 convert<Float_64>(const UInt_64 v) noexcept {
    return static_cast<Float_64>(v);
  }

  template <>
  Int_32 convert<Int_32>(const Float_32 v) noexcept {
    return _mm_cvtss_si32(_mm_set_ss(v));
  }

  template <>
  UInt_32 convert<UInt_32>(const Float_32 v) noexcept {
    // rounded as the signed conversions round; every 32-bit value is one of the wider type's
    return static_cast<UInt_32>(convert<Int_64>(v));
  }

  template <>
  Int_64 convert<Int_64>(const Float_32 v) noexcept {
#ifdef ARCH_X64
    return _mm_cvtss_si64(_mm_set_ss(v));
#else
    // let the compiler decide because "_mm_cvtss_si64" is not available on 32-bit x86
    return static_cast<Int_64>(v);
#endif
  }

  template <>
  UInt_64 convert<UInt_64>(const Float_32 v) noexcept {
    // rounded as the signed conversion rounds, whose range ends at 2^63: from there on by what lies above that
    constexpr auto Limit = 9223372036854775808.0f;
    if (v >= Limit) {
      return static_cast<UInt_64>(convert<Int_64>(v - Limit)) | (UInt_64{1} << 63);
    }
    return static_cast<UInt_64>(convert<Int_64>(v));
  }

  template <>
  Float_64 convert<Float_64>(const Float_32 v) noexcept {
    return v;
  }

  template <>
  Int_32 convert<Int_32>(const Float_64 v) noexcept {
    return _mm_cvtsd_si32(_mm_set_sd(v));
  }

  template <>
  UInt_32 convert<UInt_32>(const Float_64 v) noexcept {
    return static_cast<UInt_32>(convert<Int_64>(v));
  }

  template <>
  Int_64 convert<Int_64>(const Float_64 v) noexcept {
#ifdef ARCH_X64
    return _mm_cvtsd_si64(_mm_set_sd(v));
#else
    // let the compiler decide because "_mm_cvtsd_si64" is not available on 32-bit x86
    return static_cast<Int_64>(v);
#endif
  }

  template <>
  UInt_64 convert<UInt_64>(const Float_64 v) noexcept {
    // as from Float_32
    constexpr auto Limit = 9223372036854775808.0;
    if (v >= Limit) {
      return static_cast<UInt_64>(convert<Int_64>(v - Limit)) | (UInt_64{1} << 63);
    }
    return static_cast<UInt_64>(convert<Int_64>(v));
  }

  template <>
  Float_32 convert<Float_32>(const Float_64 v) noexcept {
    return static_cast<Float_32>(v);
  }
}
