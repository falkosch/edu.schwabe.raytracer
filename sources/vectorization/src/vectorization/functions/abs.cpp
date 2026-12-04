#include "vectorization/functions/abs.h"

#include "vectorization/accessors/component_128d.h"
#include "vectorization/accessors/component_128s.h"
#include "vectorization/constants/values.h"
#include "vectorization/selects/selects_scalar.h"

#include <cassert>
#include <limits>

namespace vectorization {
  Int_8 abs(const Int_8 value) noexcept {
    assert(value != std::numeric_limits<Int_8>::min() && "abs of minimum signed value is undefined");
    return select(value < Zero<Int_8>(), static_cast<Int_8>(-value), value);
  }

  Int_16 abs(const Int_16 value) noexcept {
    assert(value != std::numeric_limits<Int_16>::min() && "abs of minimum signed value is undefined");
    return select(value < Zero<Int_16>(), static_cast<Int_16>(-value), value);
  }

  Int_32 abs(const Int_32 value) noexcept {
    assert(value != std::numeric_limits<Int_32>::min() && "abs of minimum signed value is undefined");
    return std::abs(value);
  }

  Int_64 abs(const Int_64 value) noexcept {
    assert(value != std::numeric_limits<Int_64>::min() && "abs of minimum signed value is undefined");
    return std::llabs(value);
  }

  Float_32 abs(const Float_32 value) noexcept {
    return x(abs(_mm_set_ss(value)));
  }

  Float_64 abs(const Float_64 value) noexcept {
    return x(abs(_mm_set_sd(value)));
  }

  PackedFloat4_128 abs(const PackedFloat4_128 &values) noexcept {
    return _mm_andnot_ps(NegativeZero<PackedFloat4_128>(), values);
  }

  PackedFloat2_128 abs(const PackedFloat2_128 &values) noexcept {
    return _mm_andnot_pd(NegativeZero<PackedFloat2_128>(), values);
  }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  PackedFloat8_256 abs(const PackedFloat8_256 &values) noexcept {
    return _mm256_andnot_ps(NegativeZero<PackedFloat8_256>(), values);
  }

  PackedFloat4_256 abs(const PackedFloat4_256 &values) noexcept {
    return _mm256_andnot_pd(NegativeZero<PackedFloat4_256>(), values);
  }
#endif
}
